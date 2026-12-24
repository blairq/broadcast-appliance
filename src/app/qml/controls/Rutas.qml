// Una ruta del disco como la pide un enlace, y al revés. En Windows la unidad va sin la barra de adelante.
import QtQuick

QtObject {
    function url(ruta) {
        const r = String(ruta).replace(/\\/g, "/")
        return "file://" + (r.startsWith("/") ? "" : "/") + encodeURI(r).replace(/#/g, "%23").replace(/\?/g, "%3F")
    }
    function ruta(url) {
        const s = decodeURIComponent(String(url).replace(/^file:\/\//, ""))
        return /^\/[A-Za-z]:/.test(s) ? s.slice(1) : s.startsWith("/") ? s : "//" + s
    }
}
