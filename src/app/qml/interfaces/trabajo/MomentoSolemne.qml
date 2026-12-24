// Si el momento que está pasando es de los que no llevan nombres ni toques de más: las banderas, el Himno, un
// minuto de silencio. Los elige la escuela en «Nombres», «Opciones»; si no eligió, se los reconoce por el nombre.
import QtQuick
import BA

QtObject {
    readonly property var elegidos: ((Studio.oficio.vista.privado || {}).opciones || {}).solemnes
    readonly property var bloque: Array.from(Studio.linea.escaleta || []).find(b => b.pasos.some(p => p.estado === "alAire")) || null
    readonly property bool ahora: !!bloque && es(bloque.nombre)
    readonly property string nombre: bloque ? bloque.nombre : ""
    /// Es el último paso del momento: el toque que sigue lo termina.
    readonly property bool termina: !!bloque && !bloque.pasos.some(p => p.estado === "pendiente")
    function es(nombre) {
        return elegidos ? Array.from(elegidos).includes(nombre) : /himno|bander|silencio|anthem|flag|silence/i.test(nombre || "")
    }
}
