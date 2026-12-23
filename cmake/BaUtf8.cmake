# ============================================================================
# cmake/BaUtf8.cmake — los programas de Windows hablan UTF-8
#
# Sin esto, path::string(), getenv, argv y fopen usan la página de códigos de la
# máquina (1252 en español) y el resto del código las lee como UTF-8: un proyecto
# «Biología» no abría. El manifiesto (activeCodePage, Windows 10 1903 en adelante)
# lo arregla en el proceso entero. Lo que lleva rutas en variables de entorno usa
# además platform::leerEntorno / ponerEntorno, que andan en cualquier Windows.
#
# Va en todos los ejecutables de src/, también los de tests: se recorren al final,
# cuando ya están declarados (con DEFER corre igual si la raíz termina antes).
# ============================================================================

function(_ba_utf8_en _dir)
    get_property(_objetivos DIRECTORY "${_dir}" PROPERTY BUILDSYSTEM_TARGETS)
    foreach(_t IN LISTS _objetivos)
        get_target_property(_tipo ${_t} TYPE)
        if(_tipo STREQUAL "EXECUTABLE")
            target_sources(${_t} PRIVATE "${CMAKE_SOURCE_DIR}/cmake/BaUtf8.manifest")
        endif()
    endforeach()
    get_property(_hijas DIRECTORY "${_dir}" PROPERTY SUBDIRECTORIES)
    foreach(_h IN LISTS _hijas)
        _ba_utf8_en("${_h}")
    endforeach()
endfunction()

function(ba_utf8_aplicar)
    get_property(_dirs DIRECTORY "${CMAKE_SOURCE_DIR}" PROPERTY SUBDIRECTORIES)
    foreach(_d IN LISTS _dirs)
        string(FIND "${_d}" "${CMAKE_SOURCE_DIR}/src/" _pos)
        if(_pos EQUAL 0)
            _ba_utf8_en("${_d}")
        endif()
    endforeach()
endfunction()

# Con el enlace incremental CMake necesita mt para embeberlo: sin mt, solo en Release.
if(MSVC AND (CMAKE_MT OR CMAKE_BUILD_TYPE STREQUAL "Release"))
    cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL ba_utf8_aplicar)
endif()
