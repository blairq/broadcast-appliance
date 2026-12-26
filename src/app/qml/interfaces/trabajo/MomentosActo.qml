// Los momentos del acto, en la columna que comparte con la música y las fotos. Pide el alto de toda la lista,
// hasta la mitad de la columna: en una pantalla chica se ven el momento de ahora y los que vienen, y la música
// y las fotos siguen entrando sin deslizar.
import QtQuick
import QtQuick.Controls

Momentos {
    readonly property real columna: ApplicationWindow.window ? ApplicationWindow.window.height - 200 : 600
    peso: Math.max(1, Math.min((linea.escaleta.length * 62 + 44) / 100, columna / 200))
}
