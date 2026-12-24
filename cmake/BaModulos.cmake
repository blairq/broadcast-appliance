# ============================================================================
# cmake/BaModulos.cmake — versiones más chicas: módulos que quedan afuera
#
#   -DBA_MODULOS_EXCLUIDOS="asistente;pruebas"
#
# Los ids son los de src/core/modulos/Modulos.cpp (los mismos de Configuración → Módulos).
# Un módulo excluido va siempre apagado, figura como «no incluido en esta versión» y el
# paquete no lleva los componentes que SOLO usaba él. De fábrica, vacía: va todo.
#
# Un excluido queda afuera de tres maneras:
#
#   1. Su código no se compila: la tabla de abajo dice qué .cpp y qué .qml son SOLO de él
#      (ba_modulos_sacar los quita de las listas de src/app/CMakeLists.txt).
#   2. Quien los nombra pregunta con BA_CON_<MODULO> (0 o 1), de ConModulos.hpp, que se escribe
#      acá. Con el módulo compilado pero apagado, además, modulos::prendido("…").
#   3. Los componentes aparte que solo usaba él no se arman ni viajan:
#        asistente   BA_SIN_ASISTENTE   ba-modelo y llama.cpp (src/modelo-mac, src/modelo-llama)
#        pruebas     BA_SIN_PRUEBAS     hinchada
#
# Al excluir uno se van también los que dependen de él: DEPENDE repite lo de Modulos.cpp y
# tests/test_modulos_tabla.py revisa que digan lo mismo y que cada archivo sea de quien dice.
#
# QUÉ NO SE PUEDE SACAR aunque parezca de un módulo, porque lo usa alguien más: el Python
# (plugins, traducción y superresolución), data/rostros y ONNX Runtime (el nodo «Rostros» y
# el seguimiento PTZ del grafo de video, no solo Personas), chrome-headless (las
# fotos de las páginas), craft (los documentos del evento, no solo los carruseles).
# ============================================================================
set(BA_MODULOS_EXCLUIDOS "" CACHE STRING "Módulos que esta versión no trae (ids separados por ;)")
# Y los del version.json (cmake/BaVersion.cmake): se suman a los del comando.
list(APPEND BA_MODULOS_EXCLUIDOS ${BA_VERSION_EXCLUIR})
list(REMOVE_DUPLICATES BA_MODULOS_EXCLUIDOS)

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

# --- De quién es cada archivo -------------------------------------------------
# ba_modulo(<id> [DEPENDE <id>...] [FUENTES <.cpp>...] [VISTAS <.qml>...] [TESTS <test>...])
# Rutas relativas a src/app (FUENTES) y a src/app/qml (VISTAS). Solo lo que usa él y nadie
# más; lo compartido (la voz, el padrón, el recinto en la PTZ…) se queda. TESTS: los que
# sin el módulo no enlazan, o prueban algo que hace él (los corre la versión completa).
set(BA_MODULOS "")
function(ba_modulo id)
    cmake_parse_arguments(PARSE_ARGV 1 _m "" "" "DEPENDE;FUENTES;VISTAS;TESTS")
    if(_m_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "ba_modulo(${id}): no entiendo ${_m_UNPARSED_ARGUMENTS}")
    endif()
    set(BA_MODULOS ${BA_MODULOS} ${id} PARENT_SCOPE)
    foreach(_k DEPENDE FUENTES VISTAS TESTS)
        set(BA_MODULO_${id}_${_k} ${_m_${_k}} PARENT_SCOPE)
    endforeach()
endfunction()

ba_modulo(youtube VISTAS pages/YouTubePage.qml TESTS test_plataformas)
ba_modulo(twitch FUENTES mcp/McpTwitchTools.cpp VISTAS pages/TwitchPage.qml TESTS test_plataformas)
ba_modulo(facebook FUENTES mcp/McpFacebookTools.cpp VISTAS pages/FacebookPage.qml TESTS test_plataformas)
ba_modulo(asistente
    FUENTES mcp/McpAssistantTools.cpp mcp/McpTraduccionTools.cpp
    VISTAS pages/AssistantPage.qml controls/CapaTerminal.qml controls/EditorDisparador.qml controls/PanelNotificadores.qml)
ba_modulo(agentes DEPENDE asistente VISTAS pages/AgentesPage.qml controls/PanelOidos.qml)
ba_modulo(personas FUENTES mcp/McpRostroTools.cpp VISTAS pages/PersonasPage.qml)
ba_modulo(totems DEPENDE asistente personas
    FUENTES ui/TotemsViewModel.cpp mcp/McpTotemTools.cpp
    VISTAS controls/PanelTotems.qml)
ba_modulo(atencion DEPENDE asistente FUENTES mcp/McpAtencionTools.cpp VISTAS controls/PanelVozAtendedor.qml)
ba_modulo(asamblea
    FUENTES mcp/McpDcnTools.cpp mcp/McpDebateTools.cpp mcp/McpSesionTools.cpp
    VISTAS pages/AsambleaPage.qml controls/PanelConexionesRemotas.qml controls/PanelConferencia.qml controls/PanelIntegrantes.qml
           controls/PanelDebate.qml controls/PanelInformes.qml)
ba_modulo(publico VISTAS pages/PublicoPage.qml TESTS test_pantallas_catalogo)
ba_modulo(prompter FUENTES mcp/McpPrompterTools.cpp VISTAS pages/PrompterPage.qml)
ba_modulo(plugins VISTAS pages/PluginsPage.qml controls/PanelPlugin.qml)
ba_modulo(microfonos DEPENDE plugins FUENTES mcp/McpMicrofonosTools.cpp)
ba_modulo(carruseles FUENTES mcp/McpLaminaTools.cpp)
ba_modulo(qr VISTAS pages/QrPage.qml)
ba_modulo(botonera VISTAS pages/BotoneraPage.qml controls/EditorCara.qml controls/SelectorHerramientas.qml
    TESTS test_control_web test_selector_herramientas)
ba_modulo(pantallas_red)
ba_modulo(multiview VISTAS pages/MultiviewPage.qml)
ba_modulo(historico VISTAS pages/HistoricoPage.qml)
ba_modulo(pruebas
    FUENTES ui/StudioCapacidad.cpp ui/CapacidadViewModel.cpp ui/EnlaceViewModel.cpp ui/HistorialPruebasViewModel.cpp
            ui/PruebaAsambleaViewModel.cpp ui/PruebaSalaViewModel.cpp mcp/McpCapacidadTools.cpp mcp/McpEnlaceTools.cpp
            mcp/McpPruebaAsambleaTools.cpp mcp/McpPruebaSalaTools.cpp
    VISTAS pages/PruebasPage.qml controls/PanelCapacidad.qml controls/PanelEnlace.qml controls/PanelGenerarParaOtro.qml
           controls/PanelHistorialPruebas.qml controls/PanelPruebaAsamblea.qml controls/PanelPruebaSala.qml
           controls/GraficasPrueba.qml controls/GraficaPrueba.qml controls/OpcionDecodificar.qml
    TESTS test_capacidad_vm)

# Los que dependen de un excluido, hasta que no cambie (las dependencias se encadenan).
set(_ba_sigue ON)
while(_ba_sigue)
    set(_ba_sigue OFF)
    foreach(_m IN LISTS BA_MODULOS)
        if(NOT _m IN_LIST BA_MODULOS_EXCLUIDOS)
            foreach(_d IN LISTS BA_MODULO_${_m}_DEPENDE)
                if(_d IN_LIST BA_MODULOS_EXCLUIDOS AND NOT _m IN_LIST BA_MODULOS_EXCLUIDOS)
                    list(APPEND BA_MODULOS_EXCLUIDOS ${_m})
                    set(_ba_sigue ON)
                endif()
            endforeach()
        endif()
    endforeach()
endwhile()

# ConModulos.hpp y lo que se saca de las listas.
set(BA_MODULOS_FUENTES_AFUERA "")
set(BA_MODULOS_VISTAS_AFUERA "")
set(BA_MODULOS_TESTS_AFUERA "")
set(_ba_con "// Lo escribe cmake/BaModulos.cmake: qué módulos trae esta versión. No se edita.\n#pragma once\n")
foreach(_m IN LISTS BA_MODULOS)
    string(TOUPPER "${_m}" _M)
    if(_m IN_LIST BA_MODULOS_EXCLUIDOS)
        string(APPEND _ba_con "#define BA_CON_${_M} 0\n")
        list(APPEND BA_MODULOS_FUENTES_AFUERA ${BA_MODULO_${_m}_FUENTES})
        list(APPEND BA_MODULOS_VISTAS_AFUERA ${BA_MODULO_${_m}_VISTAS})
        list(APPEND BA_MODULOS_TESTS_AFUERA ${BA_MODULO_${_m}_TESTS})
    else()
        string(APPEND _ba_con "#define BA_CON_${_M} 1\n")
    endif()
endforeach()
# Solo si cambió: lo incluye medio programa.
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/generado/ConModulos.hpp" CONTENT "${_ba_con}" @ONLY)

# ba_modulos_sacar(<variable>): saca de una lista de fuentes (relativas a src/app o absolutas)
# las de los módulos excluidos.
function(ba_modulos_sacar variable)
    set(_l ${${variable}})
    foreach(_f IN LISTS BA_MODULOS_FUENTES_AFUERA)
        list(REMOVE_ITEM _l "${_f}" "${CMAKE_SOURCE_DIR}/src/app/${_f}")
    endforeach()
    set(${variable} ${_l} PARENT_SCOPE)
endfunction()

# ba_modulos_sacar_tests(): los tests de lo que no se compiló no se arman ni se corren.
# Al final del CMakeLists de src/app.
function(ba_modulos_sacar_tests)
    foreach(_t IN LISTS BA_MODULOS_TESTS_AFUERA)
        if(TARGET ${_t})
            set_target_properties(${_t} PROPERTIES EXCLUDE_FROM_ALL ON)
            set_tests_properties(${_t} PROPERTIES DISABLED ON)
        endif()
    endforeach()
endfunction()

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
