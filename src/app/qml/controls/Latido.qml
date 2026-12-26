// El titileo de una luz (AL AIRE, REC, una alarma), de a pasos y no con una animación.
//
// Una animación infinita de QML obliga a la ventana a dibujarse ENTERA en cada refresco del
// monitor mientras corre (60 por segundo o más, con el desenfoque de todas las tarjetas), aunque
// lo único que cambie sea un punto de 8 píxeles. Esto cambia una vez cada `interval`.
//
//   Latido { id: late; running: pill.pulse && pill.visible }
//   opacity: late.valor
import QtQuick

Timer {
    id: l
    property real bajo: 0.35
    property bool alto: true
    /// 1 y `bajo`, por turnos; quieto, 1.
    readonly property real valor: !running || alto ? 1.0 : bajo
    interval: 600
    repeat: true
    onTriggered: alto = !alto
}
