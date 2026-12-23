// Los materiales de la clase, con los temas del guion para decir a cuál va cada uno.
import QtQuick
import BA
import "../../controls"

PanelDocumentos { bloques: Studio.evento.guionVm.guion.bloques || [] }
