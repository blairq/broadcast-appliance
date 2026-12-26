// La miniatura de un paso de la línea de tiempo (escaleta, Storyboard, conducción y
// las cajas de la Línea). De dónde sale lo decide el presupuesto de LineaViewModel
// (`mini`: {fuente, clave, escena}): el programa o el PVW de la salida, una vista viva
// chica («mini:<escena>»), o una foto que se saca cada tanto SOLO si la caja se ve —
// por eso avisa con mirarFoto al aparecer y al irse—. Si el paso pone gráficos y está
// entre los que vienen, encima va la «con gráficos» (L10): la escena con sus gráficos
// y sus valores, dibujada aparte (Studio.linea.conGraficos).
import QtQuick
import BA

Rectangle {
    id: m
    /// {fuente: programa|pvw|viva|foto|"", clave, escena}
    property var mini: ({})
    /// Mostrar cuánto hace que se sacó la foto.
    property bool conEdad: true
    readonly property string fuente: mini && mini.fuente ? mini.fuente : ""
    readonly property string escena: mini && mini.escena ? mini.escena : ""
    readonly property bool esFoto: fuente === "foto" && escena !== ""
    readonly property var foto: esFoto && Studio.linea ? Studio.linea.fotos[escena] : undefined
    /// La compuesta con los gráficos del paso (no la del que está al aire: ese es el programa).
    readonly property var conGraficos: mini && mini.paso && fuente !== "programa" && Studio.linea
                                       ? Studio.linea.conGraficos[mini.paso] : undefined
    radius: 4
    color: Theme.cajaDeVideo
    clip: true

    VideoItem {
        id: video
        anchors.fill: parent
        visible: m.mini && !!m.mini.clave
        source: m.mini && m.mini.clave ? m.mini.clave : ""
        fillMode: VideoItem.Cover
    }
    Loader {
        anchors.fill: parent
        active: m.esFoto && m.foto !== undefined
        sourceComponent: ImagenViva { imagen: m.foto; ajustar: false }
    }
    Loader {
        anchors.fill: parent
        active: m.conGraficos !== undefined
        sourceComponent: ImagenViva { imagen: m.conGraficos; ajustar: false }
    }
    // Sin escena (una pausa, una espera) o la foto que todavía no llegó: el nombre.
    Text {
        anchors { fill: parent; margins: 3 }
        visible: !video.hasFrame && m.foto === undefined && m.conGraficos === undefined
        text: m.escena !== "" ? m.escena : "—"
        color: Qt.alpha(Theme.textoEnVideo, 0.6) // el fondo es negro con cualquier tema
        font.pixelSize: Math.max(8, Math.min(11, m.height / 4))
        wrapMode: Text.WrapAnywhere
        elide: Text.ElideRight
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
    // La edad de la foto: «hace 20 s» (no es en vivo).
    Text {
        anchors { right: parent.right; bottom: parent.bottom; margins: 2 }
        visible: m.conEdad && m.esFoto && m.foto !== undefined && m.height > 40
        text: Studio.linea ? qsTr("hace %1").arg(Theme.hace(Studio.linea.edadFotos[m.escena] || 0)) : ""
        color: Theme.textoEnVideo
        font.pixelSize: 9
        style: Text.Outline
        styleColor: Theme.cajaDeVideo
    }

    // Solo se fotografía lo que se ve: el ListView crea y destruye las cajas al desplazar
    // (la Suscripcion se suelta sola al destruirse la caja).
    Suscripcion { objetivo: Studio.linea; que: "foto:" + m.escena; activa: m.esFoto && m.visible && m.escena !== "" }
}
