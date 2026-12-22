# ============================================================================
# cmake/BaModulos.cmake — versiones más chicas: módulos que quedan afuera
#
#   -DBA_MODULOS_EXCLUIDOS="asistente;pruebas"
#
# Los ids son los de src/core/modulos/Modulos.cpp (los mismos de Configuración → Módulos).
# Un módulo excluido va siempre apagado, figura como «no incluido en esta versión» y el
# paquete no lleva los componentes que SOLO usaba él. De fábrica, vacía: va todo.
#
# Al excluir uno se van también los que dependen de él (lo resuelve modulos::excluidos();
# acá se mira solo lo que tiene componentes propios):
#
#   asistente   BA_SIN_ASISTENTE   ba-modelo y llama.cpp (src/modelo-mac, src/modelo-llama)
#   pruebas     BA_SIN_PRUEBAS     hinchada
#
# QUÉ NO SE PUEDE SACAR aunque parezca de un módulo, porque lo usa alguien más: el Python
# (plugins, traducción y superresolución), data/rostros y ONNX Runtime (el nodo «Rostros» y
# el seguimiento PTZ del grafo de video, no solo Personas), chrome-headless (los manuales y
# las fotos de las páginas), craft (los documentos del evento, no solo los carruseles).
# ============================================================================
set(BA_MODULOS_EXCLUIDOS "" CACHE STRING "Módulos que esta versión no trae (ids separados por ;)")

# Los ids, de donde se declaran: uno mal escrito no puede pasar callado.
set(_ba_modulos_cpp "${CMAKE_SOURCE_DIR}/src/core/modulos/Modulos.cpp")
set_property(DIRECTORY "${CMAKE_SOURCE_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_ba_modulos_cpp}")
file(READ "${_ba_modulos_cpp}" _ba_texto)
foreach(_m IN LISTS BA_MODULOS_EXCLUIDOS)
    string(FIND "${_ba_texto}" "\n        {\"${_m}\", " _ba_donde)
    if(NOT _m MATCHES "^[a-z_]+$" OR _ba_donde EQUAL -1)
        message(FATAL_ERROR "BA_MODULOS_EXCLUIDOS: no existe el módulo «${_m}» (ver src/core/modulos/Modulos.cpp)")
    endif()
endforeach()
unset(_ba_texto)

set(BA_SIN_ASISTENTE OFF)
set(BA_SIN_PRUEBAS OFF)
if("asistente" IN_LIST BA_MODULOS_EXCLUIDOS)
    set(BA_SIN_ASISTENTE ON)
endif()
if("pruebas" IN_LIST BA_MODULOS_EXCLUIDOS)
    set(BA_SIN_PRUEBAS ON)
endif()
if(BA_MODULOS_EXCLUIDOS)
    message(STATUS "Módulos que esta versión no trae: ${BA_MODULOS_EXCLUIDOS}")
endif()
