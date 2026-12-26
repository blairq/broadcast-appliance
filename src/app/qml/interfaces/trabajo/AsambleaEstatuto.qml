// Lo que dice el estatuto, en preguntas. El programa cuenta con estas reglas; no sabe cuáles corresponden.
// Las horas de las dos convocatorias se escriben con la fecha, en AsambleaCuando.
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
    readonly property bool dobles: width > 640
    property string error: ""
    function regla(d) { error = Studio.oficio.hacer("reglas", d) }
    spacing: 14

    component Pregunta: AsambleaElegir { Layout.alignment: Qt.AlignTop; Layout.preferredWidth: 1 }
    /// Cuántos tienen que estar en una convocatoria: lo más común, y otro porcentaje.
    component Cuantos: ColumnLayout {
        id: cuantos
        property string titulo: ""
        property string cual: ""
        property var valen: ({})
        property alias opciones: elegir.opciones
        Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop
        spacing: 8
        AsambleaElegir {
            id: elegir
            pregunta: cuantos.titulo; valor: (cuantos.valen.masUno ? "+" : "") + cuantos.valen.porcentaje
            onElegido: (v) => raiz.regla({ [cuantos.cual]: { porcentaje: Number(v), masUno: v[0] === "+" } })
        }
        RowLayout {
            spacing: 8
            Text { text: qsTr("Otro porcentaje"); color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
            AsambleaCampo { Layout.fillWidth: false; Layout.preferredWidth: 80; ejemplo: "50"; Accessible.name: qsTr("Otro porcentaje"); inputMethodHints: Qt.ImhFormattedNumbersOnly
                            valor: cuantos.valen.porcentaje === undefined ? "" : String(cuantos.valen.porcentaje)
                            onGuardado: (t) => raiz.regla({ [cuantos.cual]: { porcentaje: Number(String(t).replace(",", ".")) || 0, masUno: false } }) }
        }
    }

    Text {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: qsTr("Copialas de tu estatuto o reglamento. El programa cuenta con lo que elijas acá: no sabe qué exige la ley en tu lugar.")
        color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
    }
    AsambleaAvisos { error: raiz.error; avisos: !!raiz.p.constituida && !raiz.p.ensayo ? [ { que: "empezada", texto: qsTr("La asamblea ya empezó: las reglas no se cambian.") } ] : (raiz.p.avisos || []).filter(a => a.que === "dos_tercios" || a.que === "poderes") }
    GridLayout {
        Layout.fillWidth: true
        columns: raiz.dobles ? 2 : 1; columnSpacing: 24; rowSpacing: 16
        Pregunta {
            pregunta: qsTr("¿Cómo se cuentan los votos?"); valor: raiz.p.voto
            opciones: [ { t: qsTr("Uno por persona"), v: "persona" }, { t: qsTr("Uno por unidad"), v: "unidad" }, { t: qsTr("Por coeficiente"), v: "coeficiente" }, { t: qsTr("Por unidad y por coeficiente"), v: "doble" } ]
            nota: raiz.p.voto === "doble" ? qsTr("Para aprobar hay que ganar en las dos cuentas.") : ""
            onElegido: (v) => raiz.regla({ voto: v })
        }
        Pregunta {
            pregunta: qsTr("¿Y el quórum?"); valor: raiz.p.quorum
            opciones: [ { t: qsTr("Por persona"), v: "persona" }, { t: qsTr("Por unidad"), v: "unidad" }, { t: qsTr("Por coeficiente"), v: "coeficiente" }, { t: qsTr("Los dos últimos"), v: "doble" } ]
            onElegido: (v) => raiz.regla({ quorum: v })
        }
        Cuantos { titulo: qsTr("Cuántos hacen falta en la primera convocatoria"); cual: "primera"; valen: raiz.uno
                  opciones: [ { t: qsTr("Más de la mitad"), v: "+50" }, { t: "60 %", v: "60" }, { t: qsTr("Dos tercios"), v: "66.67" } ] }
        Cuantos { titulo: qsTr("Y en la segunda"); cual: "segunda"; valen: raiz.dos
                  opciones: [ { t: qsTr("Los que estén"), v: "0" }, { t: qsTr("Un tercio"), v: "+33.33" }, { t: qsTr("Un cuarto"), v: "25" } ] }
        Pregunta {
            pregunta: qsTr("¿Cuántos poderes puede traer una persona?"); valor: raiz.p.maxPoderes
            opciones: [ { t: qsTr("Sin límite"), v: 0 }, { t: "1", v: 1 }, { t: "2", v: 2 }, { t: "3", v: 3 }, { t: "5", v: 5 } ]
            onElegido: (v) => raiz.regla({ maxPoderes: v })
        }
        Pregunta {
            pregunta: qsTr("¿Qué pasa con quien debe?"); valor: raiz.e.deudor
            opciones: [ { t: qsTr("Vota igual"), v: "vota" }, { t: qsTr("Cuenta para el quórum, pero no vota"), v: "cuenta" }, { t: qsTr("No cuenta ni vota"), v: "fuera" } ]
            onElegido: (v) => raiz.regla({ deudor: v })
        }
        Pregunta {
            Layout.columnSpan: raiz.dobles ? 2 : 1
            pregunta: qsTr("¿Con qué se aprueba, si el asunto no dice otra cosa?"); valor: raiz.e.mayoria
            opciones: [ { t: qsTr("Más a favor que en contra"), v: "simple" }, { t: qsTr("Más de la mitad de los presentes"), v: "absoluta" }, { t: qsTr("Más de la mitad de todos"), v: "absoluta_miembros" },
                        { t: qsTr("Dos tercios de los presentes"), v: "dos_tercios_presentes" }, { t: qsTr("Dos tercios de todos"), v: "dos_tercios_miembros" } ]
            onElegido: (v) => raiz.regla({ mayoria: v })
        }
        Pregunta {
            visible: raiz.e.deudor === "cuenta" || raiz.e.deudor === "fuera"
            pregunta: qsTr("Cuando dice «de todos», ¿se cuentan los que deben?"); valor: raiz.e.base
            opciones: [ { t: qsTr("Solo los que pueden votar"), v: "pueden" }, { t: qsTr("Todos, deban o no"), v: "todos" } ]
            nota: qsTr("El acta dice sobre cuántos se contó.")
            onElegido: (v) => raiz.regla({ base: v })
        }
        Pregunta {
            visible: raiz.p.voto === "coeficiente" || raiz.p.voto === "doble"
            pregunta: qsTr("Si es secreto, ¿se dice cuánto coeficiente sumó cada opción?"); valor: raiz.e.sumas === "si" ? "si" : "no"
            opciones: [ { t: qsTr("No"), v: "no" }, { t: qsTr("Sí, el estatuto lo exige"), v: "si" } ]
            nota: raiz.e.sumas === "si" ? qsTr("Ojo: los coeficientes los conocen todos. Con esa suma se puede sacar quién votó qué, y el voto deja de ser secreto.") : qsTr("Se dice qué salió y cuántos votos tuvo cada una.")
            onElegido: (v) => raiz.regla({ sumas: v })
        }
    }
}
