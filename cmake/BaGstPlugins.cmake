# cmake/BaGstPlugins.cmake — qué plugins de GStreamer van, y dónde
#
# Tres grupos:
#   - los de siempre, en lib/gstreamer-1.0: GStreamer los revisa la primera vez que se abre;
#   - a pedido (datos/gst-a-pedido.json), en lib/gstreamer-1.0-a-pedido: no los revisa nadie
#     hasta que algo los pide (src/motor/APedido);
#   - repetidos (cmake/gst-plugins-repetidos.txt): no se instalan.
#
# BA_GST_PLUGINS_APARTE: los argumentos de install(DIRECTORY) que saltean los dos últimos.
# ba_gst_a_pedido(<lib/ de origen> <lib/ de destino> [COMPONENT <c>]): instala los de a pedido.
set(BA_GST_A_PEDIDO_JSON "${CMAKE_CURRENT_LIST_DIR}/../datos/gst-a-pedido.json")
set(_ba_repetidos "${CMAKE_CURRENT_LIST_DIR}/gst-plugins-repetidos.txt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${BA_GST_A_PEDIDO_JSON}" "${_ba_repetidos}")

set(BA_GST_A_PEDIDO "")
file(READ "${BA_GST_A_PEDIDO_JSON}" _ba_json)
string(JSON _ba_n LENGTH "${_ba_json}" plugins)
math(EXPR _ba_n "${_ba_n} - 1")
foreach(_i RANGE ${_ba_n})
    string(JSON _p MEMBER "${_ba_json}" plugins ${_i})
    list(APPEND BA_GST_A_PEDIDO "${_p}")
endforeach()

set(BA_GST_PLUGINS_APARTE "")
file(STRINGS "${_ba_repetidos}" _ba_lineas REGEX "^[a-z0-9]+:")
list(TRANSFORM _ba_lineas REPLACE ":.*" "")
foreach(_p IN LISTS BA_GST_A_PEDIDO _ba_lineas)
    foreach(_a "gst${_p}.dll" "libgst${_p}.so" "libgst${_p}.dylib")
        list(APPEND BA_GST_PLUGINS_APARTE PATTERN "${_a}" EXCLUDE)
    endforeach()
endforeach()

function(ba_gst_a_pedido origen destino)
    set(_hay "")
    foreach(_p IN LISTS BA_GST_A_PEDIDO)
        foreach(_a "gst${_p}.dll" "libgst${_p}.so" "libgst${_p}.dylib")
            if(EXISTS "${origen}/gstreamer-1.0/${_a}")
                list(APPEND _hay "${origen}/gstreamer-1.0/${_a}")
            endif()
        endforeach()
    endforeach()
    # PROGRAMS y no FILES: con los permisos de una biblioteca.
    install(PROGRAMS ${_hay} DESTINATION "${destino}/gstreamer-1.0-a-pedido" ${ARGN})
    install(FILES "${BA_GST_A_PEDIDO_JSON}" DESTINATION "${destino}/gstreamer-1.0-a-pedido" ${ARGN})
endfunction()
