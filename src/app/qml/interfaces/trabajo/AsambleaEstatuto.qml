// Lo que dice el estatuto, en preguntas. El programa cuenta con estas reglas; no sabe cuáles corresponden.
import QtQuick
import QtQuick.Layouts
import BA
import "../../controls"

ColumnLayout {
    id: raiz
    readonly property var p: (Studio.oficio.vista || {}).privado || ({})
    readonly property var e: p.estatuto || ({})
    readonly property var uno: p.primera || ({})
    readonly property var dos: p.segunda || ({})
    property string error: ""
    function regla(d) { error = Studio.oficio.hacer("reglas", d) }
    function hora(k, t) {
        const s = t.trim().replace(/[.hH]/g, ":").replace(/^(\d{1,2})$/, "$1:00").replace(/^(\d):/, "0$1:")
        if (s !== "" && !/^([01]\d|2[0-3]):[0-5]\d$/.test(s)) { error = qsTr("La hora va así: 19:30."); return }
        regla({ [k]: { hora: s } })
    }
    spacing: 18

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Copialas de tu estatuto o reglamento. El programa cuenta con lo que elijas acá: no sabe qué exige la ley en tu lugar.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    AsambleaAvisos { error: raiz.error }
    AsambleaElegir {
        pregunta: qsTr("¿Cómo se cuentan los votos?"); valor: raiz.p.voto
        opciones: [ { t: qsTr("Uno por persona"), v: "persona" }, { t: qsTr("Uno por unidad"), v: "unidad" }, { t: qsTr("Por coeficiente"), v: "coeficiente" }, { t: qsTr("Por unidad y por coeficiente"), v: "doble" } ]
        nota: raiz.p.voto === "doble" ? qsTr("Para aprobar hay que ganar en las dos cuentas.") : ""
        onElegido: (v) => raiz.regla({ voto: v })
    }
    AsambleaElegir {
        pregunta: qsTr("¿Y el quórum?"); valor: raiz.p.quorum
        opciones: [ { t: qsTr("Por persona"), v: "persona" }, { t: qsTr("Por unidad"), v: "unidad" }, { t: qsTr("Por coeficiente"), v: "coeficiente" }, { t: qsTr("Los dos últimos"), v: "doble" } ]
        onElegido: (v) => raiz.regla({ quorum: v })
    }
    GridLayout {
        Layout.fillWidth: true
        columns: 2; columnSpacing: 20; rowSpacing: 10
        Text { text: qsTr("Primera convocatoria"); color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
        Text { text: qsTr("Segunda convocatoria"); color: Theme.text; font { family: Theme.font; pixelSize: 15; weight: Font.DemiBold } }
        AsambleaCampo { nombre: qsTr("Hora"); ejemplo: "19:00"; valor: raiz.uno.hora || ""; onGuardado: (t) => raiz.hora("primera", t) }
        AsambleaCampo { nombre: qsTr("Hora (vacía: no hay)"); ejemplo: "19:30"; valor: raiz.dos.hora || ""; onGuardado: (t) => raiz.hora("segunda", t) }
        AsambleaElegir {
            Layout.alignment: Qt.AlignTop
            valor: (raiz.uno.masUno ? "+" : "") + raiz.uno.porcentaje
            opciones: [ { t: qsTr("Más de la mitad"), v: "+50" }, { t: "60 %", v: "60" }, { t: qsTr("Dos tercios"), v: "67" } ]
            onElegido: (v) => raiz.regla({ primera: { porcentaje: Number(v), masUno: v[0] === "+" } })
        }
        AsambleaElegir {
            Layout.alignment: Qt.AlignTop
            valor: (raiz.dos.masUno ? "+" : "") + raiz.dos.porcentaje
            opciones: [ { t: qsTr("Los que estén"), v: "0" }, { t: qsTr("Un tercio"), v: "+33" }, { t: qsTr("Un cuarto"), v: "25" } ]
            onElegido: (v) => raiz.regla({ segunda: { porcentaje: Number(v), masUno: v[0] === "+" } })
        }
        AsambleaCampo { nombre: qsTr("Otro porcentaje"); ejemplo: "50"; valor: raiz.uno.porcentaje === undefined ? "" : String(raiz.uno.porcentaje); inputMethodHints: Qt.ImhDigitsOnly
                        onGuardado: (t) => raiz.regla({ primera: { porcentaje: parseInt(t) || 0, masUno: false } }) }
        AsambleaCampo { nombre: qsTr("Otro porcentaje"); ejemplo: "0"; valor: raiz.dos.porcentaje === undefined ? "" : String(raiz.dos.porcentaje); inputMethodHints: Qt.ImhDigitsOnly
                        onGuardado: (t) => raiz.regla({ segunda: { porcentaje: parseInt(t) || 0, masUno: false } }) }
    }
    AsambleaElegir {
        pregunta: qsTr("¿Con qué se aprueba, si el asunto no dice otra cosa?"); valor: raiz.e.mayoria
        opciones: [ { t: qsTr("Más a favor que en contra"), v: "simple" }, { t: qsTr("Más de la mitad de los presentes"), v: "absoluta" }, { t: qsTr("Más de la mitad de todos"), v: "absoluta_miembros" },
                    { t: qsTr("Dos tercios de los presentes"), v: "dos_tercios_presentes" }, { t: qsTr("Dos tercios de todos"), v: "dos_tercios_miembros" } ]
        onElegido: (v) => raiz.regla({ mayoria: v })
    }
    AsambleaElegir {
        pregunta: qsTr("¿Cuántos poderes puede traer una persona?"); valor: raiz.p.maxPoderes
        opciones: [ { t: qsTr("Sin límite"), v: 0 }, { t: "1", v: 1 }, { t: "2", v: 2 }, { t: "3", v: 3 }, { t: "5", v: 5 } ]
        onElegido: (v) => raiz.regla({ maxPoderes: v })
    }
    AsambleaElegir {
        pregunta: qsTr("¿Qué pasa con quien debe?"); valor: raiz.e.deudor
        opciones: [ { t: qsTr("Vota igual"), v: "vota" }, { t: qsTr("Cuenta para el quórum, pero no vota"), v: "cuenta" }, { t: qsTr("No cuenta ni vota"), v: "fuera" } ]
        onElegido: (v) => raiz.regla({ deudor: v })
    }
}
