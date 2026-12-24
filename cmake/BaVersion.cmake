# ============================================================================
# cmake/BaVersion.cmake — qué versión del programa se compila
#
#   -DBA_VERSION_ARCHIVO=/ruta/version.json      (de fábrica: versiones/completa)
#
# Una versión especializada (la de los maestros, la de una iglesia) es ESTE árbol más un
# archivo: el nombre, con qué ventana abre, qué módulos no trae y qué plantillas ofrece. No
# se copia ni se edita código del programa: por eso una versión derivada toma lo nuevo del
# repositorio base cambiando solo contra qué commit se compila (docs/desarrollo/VERSIONES.md).
#
#   id             minúsculas, números y «-»: distingue lo que esta versión deja en la máquina
#   nombre         el que se ve (ventanas, avisos, acceso directo, Propiedades del .exe)
#   identificador  el de macOS y el de los paquetes: io.github.<quien>.<que>
#   paquete        cómo empiezan los archivos de dist/ (letras, números y «-»)
#   repositorio    dueño/nombre en GitHub: el enlace del cartel de carga
#   interfaz       «operador», una de src/app/qml/interfaces/ («Minima») o un .qml al lado
#                  del archivo («interfaz/Clase.qml»; van todos los .qml de esa carpeta)
#   excluir        ids de módulos que no trae (cmake/BaModulos.cmake). Opcional
#   plantillas     ids de escenario (assets/idiomas/es/guias/escenarios). Opcional: todas
#   asistente      con qué motor arranca el asistente (ids de agent/AgentViewModel.cpp: «local»,
#                  «claude-cuenta»…) o «elegir»: lo elige la persona la primera vez. Se instala y se
#                  prende solo al abrir. Opcional: lo prende uno
#   iconos         carpeta al lado del archivo, con los mismos nombres que assets/icons. Opcional
#
# Las plantillas propias van en plantillas/<idioma>/<nombre>/, al lado del archivo, con la
# misma forma que assets/demo.
#
# Deja: BA_VERSION_ID, _NOMBRE, _IDENTIFICADOR, _PAQUETE, _REPOSITORIO, _DIR, _QML (qrc:/…),
# _QML_PROPIOS, _EXCLUIR, _PLANTILLAS e _ICONOS; y BaPrograma.hpp, que lee
# src/core/programa/Programa.cpp. Lo incluye también la parte /MT de Windows (launcher y gateway).
# ============================================================================
set(BA_VERSION_ARCHIVO "" CACHE FILEPATH "El version.json de la versión que se compila (vacío: la completa)")
set(_ba_ver "${BA_VERSION_ARCHIVO}")
if(NOT _ba_ver)
    set(_ba_ver "${CMAKE_SOURCE_DIR}/versiones/completa/version.json")
endif()
get_filename_component(_ba_ver "${_ba_ver}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
if(NOT EXISTS "${_ba_ver}")
    message(FATAL_ERROR "BA_VERSION_ARCHIVO: no existe ${_ba_ver}")
endif()
set_property(DIRECTORY "${CMAKE_SOURCE_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_ba_ver}")
get_filename_component(BA_VERSION_DIR "${_ba_ver}" DIRECTORY)
file(READ "${_ba_ver}" _ba_json)

# Una clave mal escrita («exluir») no puede pasar callada.
string(JSON _n ERROR_VARIABLE _e LENGTH "${_ba_json}")
if(_e)
    message(FATAL_ERROR "${_ba_ver}: no es un JSON válido (${_e})")
endif()
set(_ba_claves id nombre identificador paquete repositorio interfaz excluir plantillas asistente iconos)
math(EXPR _n "${_n} - 1")
foreach(_i RANGE ${_n})
    string(JSON _k MEMBER "${_ba_json}" ${_i})
    if(NOT _k IN_LIST _ba_claves)
        message(FATAL_ERROR "${_ba_ver}: no existe la clave «${_k}» (van: ${_ba_claves})")
    endif()
endforeach()

function(_ba_ver_texto clave patron salida)
    string(JSON _v ERROR_VARIABLE _e GET "${_ba_json}" ${clave})
    if(_e OR NOT _v MATCHES "${patron}")
        message(FATAL_ERROR "${_ba_ver}: «${clave}» falta o no vale (${patron})")
    endif()
    set(${salida} "${_v}" PARENT_SCOPE)
endfunction()
function(_ba_ver_lista clave salida)
    set(_l "")
    string(JSON _t ERROR_VARIABLE _e TYPE "${_ba_json}" ${clave})
    if(NOT _e)
        if(NOT _t STREQUAL "ARRAY")
            message(FATAL_ERROR "${_ba_ver}: «${clave}» tiene que ser una lista")
        endif()
        string(JSON _n LENGTH "${_ba_json}" ${clave})
        if(_n GREATER 0)
            math(EXPR _n "${_n} - 1")
            foreach(_i RANGE ${_n})
                string(JSON _v GET "${_ba_json}" ${clave} ${_i})
                list(APPEND _l "${_v}")
            endforeach()
        endif()
    endif()
    set(${salida} "${_l}" PARENT_SCOPE)
endfunction()

_ba_ver_texto(id "^[a-z][a-z0-9-]*$" BA_VERSION_ID)
# Va adentro de un .rc, un plist y un .hpp: sin comillas, barras ni símbolos de XML.
_ba_ver_texto(nombre "^[^]\"\\\\<>&;[]+$" BA_VERSION_NOMBRE)
_ba_ver_texto(identificador "^[A-Za-z0-9.-]+$" BA_VERSION_IDENTIFICADOR)
_ba_ver_texto(paquete "^[A-Za-z0-9-]+$" BA_VERSION_PAQUETE)
_ba_ver_texto(repositorio "^[A-Za-z0-9._-]+/[A-Za-z0-9._-]+$" BA_VERSION_REPOSITORIO)
_ba_ver_texto(interfaz "^[A-Za-z0-9_./-]+$" _ba_interfaz)
set(BA_VERSION_ASISTENTE "")
string(JSON _t ERROR_VARIABLE _e TYPE "${_ba_json}" asistente)
if(NOT _e)
    _ba_ver_texto(asistente "^[a-z][a-z-]*$" BA_VERSION_ASISTENTE)
endif()
_ba_ver_lista(excluir BA_VERSION_EXCLUIR)
_ba_ver_lista(plantillas BA_VERSION_PLANTILLAS)

# La ventana con la que abre.
set(BA_VERSION_QML_PROPIOS "")
if(_ba_interfaz STREQUAL "operador")
    set(BA_VERSION_QML "qrc:/qml/Main.qml")
elseif(_ba_interfaz MATCHES "\\.qml$")
    get_filename_component(_ba_qml "${_ba_interfaz}" ABSOLUTE BASE_DIR "${BA_VERSION_DIR}")
    get_filename_component(_ba_qml_dir "${_ba_qml}" DIRECTORY)
    get_filename_component(_ba_qml "${_ba_qml}" NAME)
    set(BA_VERSION_QML "qrc:/qml/interfaces/${_ba_qml}")
    file(GLOB BA_VERSION_QML_PROPIOS CONFIGURE_DEPENDS "${_ba_qml_dir}/*.qml")
    if(NOT "${_ba_qml_dir}/${_ba_qml}" IN_LIST BA_VERSION_QML_PROPIOS)
        message(FATAL_ERROR "${_ba_ver}: no existe la interfaz ${_ba_qml_dir}/${_ba_qml}")
    endif()
    foreach(_f IN LISTS BA_VERSION_QML_PROPIOS)
        get_filename_component(_n "${_f}" NAME)
        if(EXISTS "${CMAKE_SOURCE_DIR}/src/app/qml/interfaces/${_n}")
            message(FATAL_ERROR "${_ba_ver}: ${_n} ya es una interfaz del programa: ponele otro nombre")
        endif()
    endforeach()
else()
    set(BA_VERSION_QML "qrc:/qml/interfaces/${_ba_interfaz}.qml")
    if(NOT EXISTS "${CMAKE_SOURCE_DIR}/src/app/qml/interfaces/${_ba_interfaz}.qml")
        message(FATAL_ERROR "${_ba_ver}: no existe la interfaz «${_ba_interfaz}» (src/app/qml/interfaces)")
    endif()
endif()

foreach(_p IN LISTS BA_VERSION_PLANTILLAS)
    if(NOT EXISTS "${CMAKE_SOURCE_DIR}/assets/idiomas/es/guias/escenarios/${_p}.md")
        message(FATAL_ERROR "${_ba_ver}: no existe el escenario «${_p}» (assets/idiomas/es/guias/escenarios)")
    endif()
endforeach()

# Los íconos: los de la versión, y los del programa para el tamaño que no traiga.
set(BA_VERSION_ICONOS "${CMAKE_SOURCE_DIR}/assets/icons")
string(JSON _ba_iconos ERROR_VARIABLE _e GET "${_ba_json}" iconos)
if(NOT _e)
    get_filename_component(_ba_iconos "${_ba_iconos}" ABSOLUTE BASE_DIR "${BA_VERSION_DIR}")
    if(NOT IS_DIRECTORY "${_ba_iconos}")
        message(FATAL_ERROR "${_ba_ver}: no existe la carpeta de íconos ${_ba_iconos}")
    endif()
    set(BA_VERSION_ICONOS "${CMAKE_BINARY_DIR}/generado/iconos")
    file(GLOB _ba_l CONFIGURE_DEPENDS "${_ba_iconos}/broadcast-appliance*")
    if(NOT _ba_l)
        message(FATAL_ERROR "${_ba_ver}: ${_ba_iconos} no tiene ningún broadcast-appliance*.png, .ico, .svg ni .icns")
    endif()
    # Con configure_file, que mira el contenido: file(COPY) mira la fecha, y dos íconos bajados juntos de git
    # tienen la misma, así que quedaba el de la versión anterior.
    file(GLOB _ba_base CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/assets/icons/broadcast-appliance*")
    foreach(_f IN LISTS _ba_base _ba_l)
        get_filename_component(_n "${_f}" NAME)
        if(EXISTS "${_ba_iconos}/${_n}")
            set(_f "${_ba_iconos}/${_n}")
        endif()
        configure_file("${_f}" "${BA_VERSION_ICONOS}/${_n}" COPYONLY)
    endforeach()
    set_property(DIRECTORY "${CMAKE_SOURCE_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_ba_l})
endif()

# configure_file no toca el archivo si no cambió: no se recompila nada de más.
configure_file("${CMAKE_SOURCE_DIR}/cmake/BaPrograma.hpp.in" "${CMAKE_BINARY_DIR}/generado/BaPrograma.hpp" @ONLY)
message(STATUS "Versión: ${BA_VERSION_ID} («${BA_VERSION_NOMBRE}», ${BA_VERSION_QML})")

# Al instalar, CMake saltea un archivo si el que ya está tiene la misma fecha, aunque diga otra cosa. Lo que
# cambia de una versión a otra (la página, las plantillas) baja junto de git, con la misma fecha: en la misma
# carpeta quedaba lo de la versión anterior, y una plantilla propia no pisaba a la común. Entre
# ba_instalar_siempre(ON) y ba_instalar_siempre(OFF) se copia siempre.
function(ba_instalar_siempre si)
    if(si)
        install(CODE "set(ENV{CMAKE_INSTALL_ALWAYS} 1)" COMPONENT bundle)
    else()
        install(CODE "unset(ENV{CMAKE_INSTALL_ALWAYS})" COMPONENT bundle)
    endif()
endfunction()

# Lo de fábrica que es de un oficio: la ficha (grafico.json, plugin.json) dice «versiones», los ids que
# lo llevan, y la completa lo lleva siempre. Deja en `salida` los argumentos para que install(DIRECTORY)
# saltee lo de las otras versiones.
function(ba_version_ajenos dir ficha salida)
    set(_r "")
    file(GLOB _l CONFIGURE_DEPENDS "${dir}/*/${ficha}")
    foreach(_f IN LISTS _l)
        file(READ "${_f}" _t)
        string(JSON _v ERROR_VARIABLE _e GET "${_t}" versiones)
        if(NOT _e AND NOT BA_VERSION_ID STREQUAL "completa" AND NOT _v MATCHES "\"${BA_VERSION_ID}\"")
            get_filename_component(_n "${_f}" DIRECTORY)
            get_filename_component(_n "${_n}" NAME)
            list(APPEND _r PATTERN "${_n}" EXCLUDE)
        endif()
    endforeach()
    set(${salida} "${_r}" PARENT_SCOPE)
endfunction()

# Un texto para una cadena L"..." de un .rc, solo con ASCII: cada letra de afuera (ñ, é), como
# \xNNNN. llvm-rc no acepta otra cosa sin que se le diga la página de códigos, y corta con error.
function(_ba_rc_texto texto salida)
    string(HEX "${texto}" _hex)
    string(LENGTH "${_hex}" _largo)
    set(_r "")
    set(_i 0)
    while(_i LESS _largo)
        string(SUBSTRING "${_hex}" ${_i} 2 _b)
        math(EXPR _v "0x${_b}")
        if(_v LESS 128)
            string(ASCII ${_v} _c)
            string(APPEND _r "${_c}")
            math(EXPR _i "${_i} + 2")
            continue()
        elseif(_v LESS 224) # dos bytes en UTF-8
            math(EXPR _v "${_v} & 0x1F")
            set(_siguen 1)
        elseif(_v LESS 240) # tres
            math(EXPR _v "${_v} & 0x0F")
            set(_siguen 2)
        else()
            message(FATAL_ERROR "«${texto}»: el nombre de la versión tiene un símbolo que no entra en las propiedades del .exe")
        endif()
        math(EXPR _i "${_i} + 2")
        foreach(_k RANGE 1 ${_siguen})
            string(SUBSTRING "${_hex}" ${_i} 2 _b)
            math(EXPR _v "(${_v} << 6) | (0x${_b} & 0x3F)")
            math(EXPR _i "${_i} + 2")
        endforeach()
        # Siempre cuatro cifras: con menos, la letra que sigue («a», «e») se leería como otra.
        math(EXPR _v "${_v} + 0x10000" OUTPUT_FORMAT HEXADECIMAL)
        string(SUBSTRING "${_v}" 3 4 _v)
        string(APPEND _r "\\x${_v}")
    endwhile()
    set(${salida} "${_r}" PARENT_SCOPE)
endfunction()

# Un .rc con el nombre y el número de la versión (los dos .exe): el del árbol trae los de fábrica.
function(ba_version_rc origen salida)
    get_filename_component(_n "${origen}" NAME)
    file(READ "${origen}" _t)
    _ba_rc_texto("${BA_VERSION_NOMBRE}" _nombre)
    string(REPLACE "\"Broadcast Appliance" "L\"${_nombre}" _t "${_t}")
    # Windows pide cuatro números: los que el proyecto no trae van en 0.
    set(_num "")
    foreach(_p MAJOR MINOR PATCH TWEAK)
        if("${PROJECT_VERSION_${_p}}" STREQUAL "")
            list(APPEND _num 0)
        else()
            list(APPEND _num ${PROJECT_VERSION_${_p}})
        endif()
    endforeach()
    list(JOIN _num ", " _comas)
    list(JOIN _num "." _puntos)
    string(REPLACE "VERSION 0, 0, 0, 0" "VERSION ${_comas}" _t "${_t}")
    string(REPLACE "\"0.0.0.0\"" "\"${_puntos}\"" _t "${_t}")
    set(_out "${CMAKE_CURRENT_BINARY_DIR}/generado/${_n}")
    set(_antes "")
    if(EXISTS "${_out}")
        file(READ "${_out}" _antes)
    endif()
    if(NOT _t STREQUAL _antes)
        file(WRITE "${_out}" "${_t}")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${origen}")
    set(${salida} "${_out}" PARENT_SCOPE)
endfunction()
