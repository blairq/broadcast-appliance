// Un video por partido, para darle a cada club el suyo.
import QtQuick
import BA

VideosPorParte {
    TorneoDatos { id: d }
    partes: Array.from(d.mio.partes || [])
    alGrabar: qsTr("Cuando dejes de grabar, acá se saca un video de cada partido.")
    sinPartes: qsTr("Todavía no hay partidos grabados. Grabá la jornada y cada uno queda con su hora.")
    explicacion: qsTr("Un archivo por partido, con los nombres de los equipos, desde que empieza hasta que termina. La grabación entera no se toca.")
}
