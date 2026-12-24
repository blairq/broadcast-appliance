// La puesta en marcha: lo que se hace una vez, para que después ande solo. Cada punto dice si está
// hecho mirando el programa, no una tilde que se olvida; lo que el programa no puede mirar, lo dice.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import BA
import "../../controls"

BloqueCartelera {
    id: raiz
    readonly property var sis: Studio.system
    readonly property var arranque: sis.inicio || ({})
    readonly property var aparatos: Studio.controlWeb ? Studio.controlWeb.aparatos : []
    readonly property var vivas: ventana && ventana.vivas !== undefined ? ventana.vivas : null
    readonly property var teles: v ? Array.from(v.pantallas) : []
    readonly property string carta: Studio.direcciones && Studio.direcciones.porId.evento ? Studio.direcciones.porId.evento.remoto || "" : ""
    readonly property bool hayPrecios: !!v && Array.from(v.listas).some(l => l.items.length > 0)
    readonly property bool todasAndan: teles.length > 0 && !!vivas && teles.every(t => vivas[t.nombre])
    // Los precios de una planilla (plugin «precios-planilla»): apagado no corre nada.
    readonly property var plugins: Studio.modulos.prendidos.plugins ? Studio.plugins : null
    readonly property string idPlanilla: "precios-planilla"
    readonly property var planilla: plugins ? Array.from(plugins.lista).find(p => p.id === idPlanilla) || null : null
    property string enlacePlanilla: ""
    onPlanillaChanged: enlacePlanilla = planilla ? JSON.parse(plugins.configTexto(idPlanilla)).enlace || "" : ""
    readonly property var lectura: plugins && plugins.valores[idPlanilla] ? plugins.valores[idPlanilla] : ({})
    readonly property bool hayPlanilla: planilla !== null || (!!plugins && Array.from(plugins.ejemplos).some(e => e.ejemplo === idPlanilla))
    readonly property bool leePlanilla: enlacePlanilla !== "" && !!planilla && planilla.estado === "corriendo" && lectura.estado === "bien"
    readonly property string diceLaPlanilla: {
        if (enlacePlanilla === "") return qsTr("Para varios locales: los precios se cambian una vez en una planilla compartida y cada local los toma solo.")
        if (!planilla || planilla.estado !== "corriendo") return qsTr("La lectura está parada. Las teles siguen con los últimos precios.")
        const que = { bien: qsTr("Leída: %1. Productos: %2.").arg(cuando(lectura.leida || 0)).arg(lectura.productos || 0),
                      enlace: qsTr("Ese enlace no es de una planilla. Copialo de nuevo desde «Compartir»."),
                      permiso: qsTr("La planilla no está compartida. En «Compartir», elegí que la pueda ver cualquiera que tenga el enlace."),
                      red: qsTr("No se pudo leer: falta internet o la planilla no contesta. Las teles siguen con los últimos precios."),
                      grande: qsTr("Esa planilla es demasiado grande para ser una lista de precios."),
                      columnas: qsTr("Falta el encabezado: la planilla necesita una columna «Producto» y una «Precio»."),
                      vacia: qsTr("La planilla no tiene ningún producto con precio."),
                      programa: qsTr("No se pudieron cambiar los precios: %1").arg(lectura.detalle || "") }
        return que[lectura.estado] || qsTr("Leyendo la planilla…")
    }
    function usarPlanilla(enlace) {
        if (!planilla && !plugins.copiarEjemplo(idPlanilla, idPlanilla)) return qsTr("No se pudo prender la lectura de la planilla.")
        const e = plugins.guardarConfig(idPlanilla, JSON.stringify(Object.assign(JSON.parse(plugins.configTexto(idPlanilla)), { enlace: enlace })))
        if (e === "") { enlacePlanilla = enlace; plugins.prender(idPlanilla, enlace !== "") }
        return e
    }
    readonly property var puntos: [
        { id: "datos", hecho: hayPrecios || (!!v && v.puestos.length > 0), titulo: qsTr("Los precios o los turnos, cargados"),
          detalle: v && v.privado.faltan.length > 0 ? Array.from(v.privado.faltan).slice(0, 3).map(f => f.texto).join(" ") : "" },
        { id: "teles", hecho: todasAndan, titulo: qsTr("Todas las teles andando"),
          detalle: teles.length === 0 ? qsTr("Agregalas en «Teles», una por pantalla.") : todasAndan ? "" : qsTr("Sin contestar: %1.").arg(teles.filter(t => !vivas || !vivas[t.nombre]).map(t => t.nombre).join(", ")) },
        { id: "arranque", hecho: arranque.activo === true, titulo: qsTr("Que el programa se abra solo al prender la computadora"),
          detalle: "", accion: arranque.activo === true ? "" : qsTr("Prenderlo"), hace: () => { const e = sis.inicioPoner(true); if (e) Studio.notify(e, "error") } },
        { id: "corte", hecho: null, titulo: qsTr("Que todo vuelva después de un corte de luz"),
          detalle: Array.from(arranque.notas || []).join(" ") || qsTr("La computadora tiene que prenderse sola cuando vuelve la luz y entrar sin pedir la clave.") },
        { id: "celular", hecho: aparatos.length > 0, titulo: qsTr("El teléfono de quien atiende, emparejado"),
          detalle: aparatos.length > 0 ? aparatos.map(a => a.nombre).join(", ") : qsTr("Se escanea una vez y queda. Cambia precios, avisos, turnos y teles, nada más.") ,
          accion: qsTr("Emparejar un teléfono"), hace: () => Studio.control.emparejarPaginaUi("mostrador", qsTr("El mostrador")),
          otra: aparatos.length > 0 ? qsTr("Ver los emparejados") : "", haceOtra: () => ventana.sacar("pagina:enlaces") },
        { id: "carta", hecho: carta !== "" ? true : null, titulo: qsTr("El código QR de la carta, si lo vas a usar"),
          detalle: carta !== "" ? qsTr("Imprimilo solo si la dirección es fija: con una que cambia, el papel deja de andar.") : qsTr("Hace falta el acceso desde internet, así el cliente la abre con sus datos."),
          accion: carta !== "" ? qsTr("Ver el código") : "", hace: () => Studio.mostrarQr(carta, qsTr("La carta"), "", "verde") }
    ].concat(!hayPlanilla ? [] : [
        { id: "planilla", hecho: enlacePlanilla === "" ? null : leePlanilla, titulo: qsTr("Los precios desde una planilla, si tenés varios locales"),
          detalle: diceLaPlanilla,
          accion: enlacePlanilla === "" ? qsTr("Conectar una planilla") : qsTr("Cambiar"), hace: () => hojaPlanilla.abrir(),
          otra: enlacePlanilla !== "" && !!planilla && planilla.estado === "corriendo" ? qsTr("Leer ahora") : "", haceOtra: () => plugins.controlUi(idPlanilla, "leer_ahora", "{}") }
    ])
    dato: qsTr("%1 de %2").arg(puntos.filter(p => p.hecho === true).length).arg(puntos.length)

    Connections {
        target: Studio.control
        function onPaginaEmparejada(m) {
            if (m.pagina !== "mostrador") return
            if (m.error) Studio.notify(m.error, "error")
            else Studio.mostrarQr(m.url, qsTr("El mostrador"), qsTr("Escanealo con el teléfono y aprobalo acá."), "verde")
        }
    }
    // Un teléfono que escaneó y espera: se aprueba solo para el oficio, aunque haya pedido más.
    Repeater {
        model: Studio.controlWeb ? Studio.controlWeb.solicitudes : []
        delegate: Rectangle {
            id: pide
            required property var modelData
            Layout.fillWidth: true
            implicitHeight: 62
            radius: Theme.redondeo(14)
            color: Theme.destacado
            RowLayout {
                anchors { fill: parent; leftMargin: 16; rightMargin: 12 }
                spacing: 8
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight
                    text: qsTr("«%1» quiere entrar (%2).").arg(pide.modelData.nombre || "?").arg(pide.modelData.ip || "?")
                    color: Theme.sobre(Theme.destacado); font { family: Theme.font; pixelSize: 16; weight: Font.Bold }
                }
                GlassButton { implicitHeight: 42; letra: 14; active: true; activeColor: Theme.bg; text: qsTr("No es de acá"); onClicked: Studio.controlWeb.aprobarUi(pide.modelData.id, false, "") }
                GlassButton { implicitHeight: 42; letra: 14; active: true; activeColor: Theme.bg; text: qsTr("Aprobar"); onClicked: Studio.controlWeb.aprobarUi(pide.modelData.id, true, "oficio") }
            }
        }
    }
    ListView {
        Layout.fillWidth: true; Layout.fillHeight: true
        clip: true
        spacing: 10
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}
        model: raiz.puntos
        delegate: Rectangle {
            id: punto
            required property var modelData
            width: ListView.view.width
            height: fila.implicitHeight + 28
            radius: Theme.redondeo(14)
            color: Theme.panel
            GridLayout {
                id: fila
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 16 }
                // En una columna angosta los botones van abajo, no aplastan el texto.
                readonly property bool angosta: punto.width < 620
                columnSpacing: 14; rowSpacing: 10
                Rectangle {
                    Layout.row: 0; Layout.column: 0
                    implicitWidth: 32; implicitHeight: 32; radius: Theme.redondeo(16)
                    color: punto.modelData.hecho === true ? Theme.ok : "transparent"
                    border { width: punto.modelData.hecho === true ? 0 : 2; color: Theme.textDim }
                    Text { anchors.centerIn: parent; text: punto.modelData.hecho === true ? "✓" : punto.modelData.hecho === null ? "?" : ""; color: punto.modelData.hecho === true ? Theme.sobre(Theme.ok) : Theme.textDim; font { pixelSize: 17; weight: Font.Bold } }
                }
                ColumnLayout {
                    Layout.row: 0; Layout.column: 1
                    Layout.fillWidth: true
                    spacing: 2
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: punto.modelData.titulo; color: Theme.text; font { family: Theme.font; pixelSize: 17; weight: Font.Bold } }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; visible: text !== ""; text: punto.modelData.detalle; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 } }
                }
                RowLayout {
                    Layout.row: fila.angosta ? 1 : 0; Layout.column: fila.angosta ? 1 : 2
                    visible: !!punto.modelData.accion || !!punto.modelData.otra
                    spacing: 8
                    GlassButton { visible: !!punto.modelData.otra; implicitHeight: 42; letra: 14; text: punto.modelData.otra || ""; onClicked: punto.modelData.haceOtra() }
                    GlassButton { visible: !!punto.modelData.accion; implicitHeight: 42; letra: 14; text: punto.modelData.accion || ""; onClicked: punto.modelData.hace() }
                }
            }
        }
    }

    HojaCartelera {
        id: hojaPlanilla
        function abrir() { enlace.text = raiz.enlacePlanilla; open(); enlace.enfocar() }
        titulo: qsTr("Los precios desde una planilla")
        aceptar: qsTr("Usar esta planilla")
        hace: () => /^https:\/\/\S+$/.test(enlace.text.trim()) ? raiz.usarPlanilla(enlace.text.trim()) : (Studio.notify(qsTr("Pegá el enlace completo, que empieza con https://."), "error"), "enlace")
        CampoCartelera { id: enlace; nombre: qsTr("El enlace de la planilla"); placeholderText: "https://docs.google.com/spreadsheets/d/…"
                         ayuda: qsTr("En Google Sheets: «Compartir», cualquiera que tenga el enlace puede ver, y copiar el enlace. Quien lo tenga ve toda la planilla: no pongas ahí costos ni datos de clientes.") }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font { family: Theme.font; pixelSize: 14 }
               text: qsTr("La primera fila lleva los nombres de las columnas: Producto y Precio, y si querés Lista y Detalle.") }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font { family: Theme.font; pixelSize: 14 }
               text: qsTr("Se lee cada dos minutos y cambia solo lo que se tocó en la planilla. Lo que cambies desde el teléfono en un local queda en ese local. Borrar un renglón de la planilla no saca el producto de la tele.") }
        GlassButton { visible: raiz.enlacePlanilla !== ""; text: qsTr("Dejar de usarla"); onClicked: { const e = raiz.usarPlanilla(""); if (e) Studio.notify(e, "error"); else hojaPlanilla.close() } }
    }
}
