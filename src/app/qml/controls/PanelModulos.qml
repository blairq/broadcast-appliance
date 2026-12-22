// Configuración → Módulos: qué secciones del programa se usan en este equipo.
//
// Un módulo apagado no se esconde: al próximo arranque no se crea su página ni arranca lo
// suyo. Por eso nada cambia en el acto y arriba aparece el aviso con el botón de reiniciar.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA

ScrollView {
    id: panel
    clip: true
    contentWidth: availableWidth
    readonly property var m: Studio.modulos
    property string error: ""

    ColumnLayout {
        width: panel.availableWidth
        spacing: 12

        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 13
            text: qsTr("Apagá lo que este equipo no usa: no arranca, no ocupa memoria ni procesador y sus páginas no aparecen. Es de esta máquina (no del evento) y no borra nada: al prenderlo de nuevo está todo como lo dejaste.")
        }
        Seccion {
            visible: panel.m.pendiente
            resaltado: Theme.warn
            titulo: qsTr("Falta reiniciar")
            subtitulo: qsTr("Lo que cambiaste empieza a regir cuando el programa vuelva a abrir.")
            GlassButton {
                text: qsTr("Reiniciar ahora")
                onClicked: {
                    const reiniciar = () => panel.error = Studio.app.reiniciarPrograma(qsTr("Cambiando los módulos: la app se reinicia"))
                    if (!Studio.app.impactoDeCerrar.hay) return reiniciar()
                    ApplicationWindow.window.confirm({
                        title: qsTr("¿Reiniciar ahora?"),
                        text: qsTr("Hay algo al aire, grabando o gente conectada: reiniciar lo corta."),
                        accept: qsTr("Reiniciar igual"), reject: qsTr("Cancelar"), action: reiniciar })
                }
            }
        }
        Text { visible: panel.error !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.live; font.pixelSize: 12; text: panel.error }

        Seccion {
            titulo: qsTr("Perfil")
            subtitulo: panel.m.perfil === "a_medida" ? qsTr("A medida: elegiste los módulos de a uno.") : (panel.elegido.descripcion || "")
            Flow {
                Layout.fillWidth: true
                spacing: 8
                Repeater {
                    model: panel.m.perfiles
                    delegate: GlassButton {
                        required property var modelData
                        text: modelData.nombre
                        active: panel.m.perfil === modelData.id
                        onClicked: panel.error = panel.m.ponerPerfil(modelData.id)
                        ToolTip.visible: hovered; ToolTip.delay: 400; ToolTip.text: modelData.descripcion
                    }
                }
            }
        }
        Seccion {
            titulo: qsTr("Interfaz liviana")
            subtitulo: qsTr("Para equipos con la placa de video integrada: tarjetas sin desenfoque, páginas que se arman recién al abrirlas y vistas previas más chicas. No cambia lo que sale al aire ni lo que se graba.")
            RowLayout {
                spacing: 10
                GlassButton {
                    text: qsTr("Poner liviana"); active: panel.m.liviana
                    onClicked: panel.error = panel.m.ponerLiviana(true)
                }
                GlassButton {
                    text: qsTr("Como viene de fábrica"); active: !panel.m.liviana
                    onClicked: panel.error = panel.m.ponerLiviana(false)
                }
            }
        }
        Repeater {
            model: panel.m.lista
            delegate: Seccion {
                id: fila
                required property var modelData
                titulo: modelData.nombre
                subtitulo: modelData.descripcion
                extra: Toggle {
                    checked: fila.modelData.prendido
                    visible: fila.modelData.incluido
                    onToggled: (w) => panel.error = panel.m.poner(fila.modelData.id, w)
                }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textFaint; font.pixelSize: 11
                    text: !fila.modelData.incluido ? qsTr("No incluido en esta versión") : qsTr("Qué se ahorra: %1").arg(fila.modelData.arranca)
                          + (fila.modelData.depende.length > 0 ? "\n" + qsTr("Necesita: %1").arg(fila.modelData.depende.join(", ")) : "")
                          + (fila.modelData.prendido !== fila.modelData.ahora
                             ? "\n" + (fila.modelData.prendido ? qsTr("Se prende al reiniciar") : qsTr("Se apaga al reiniciar")) : "")
                }
            }
        }
    }
    readonly property var elegido: {
        for (const p of panel.m.perfiles) if (p.id === panel.m.perfil) return p
        return ({})
    }
}
