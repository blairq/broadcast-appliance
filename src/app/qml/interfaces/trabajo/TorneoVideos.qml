// Un video por partido, para darle a cada club el suyo.
import QtQuick
import QtQuick.Layouts
import BA

VideosPorParte {
    TorneoDatos { id: d }
    partes: Array.from(d.mio.partes || [])
    alGrabar: qsTr("Cuando dejes de grabar, acá se saca un video de cada partido.")
    sinPartes: qsTr("Todavía no hay partidos grabados. Grabá la jornada y cada uno queda con su hora.")
    explicacion: qsTr("Un archivo por partido, con los nombres de los equipos, desde que empieza hasta que termina. La grabación entera no se toca.")
    Text {
        // Se transmite tapado y se graba sin tapar: el club que recibe el archivo tiene que saberlo.
        readonly property var cuidado: (Array.from(Studio.salidas.filasLista || []).find(s => s.porOmision) || {}).cuidado || ({})
        visible: cuidado.modo === "tapar" && cuidado.grabacion !== true
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Estos videos llevan las caras sin tapar: se taparon solo en la transmisión. Pasalos con permiso de las familias.")
        color: Theme.warn; font { family: Theme.font; pixelSize: 13; weight: Font.DemiBold }
    }
    Text {
        readonly property var cuales: Array.from(d.mio.sinVideo || [])
        visible: cuales.length > 0 && !Studio.aire.recording
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Sin video: %1. Se cargó solo el resultado, o en ese momento no se estaba grabando.").arg(cuales.join(", "))
        color: Theme.textDim; font { family: Theme.font; pixelSize: 13 }
    }
}
