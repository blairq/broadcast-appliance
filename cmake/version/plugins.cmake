# Los plugins propios de la versión (versiones/<id>/plugins/<plugin>/), en dos lugares:
#  - con los ejemplos: el asistente y la ventana los copian al proyecto cuando alguien los prende;
#  - adentro de cada plantilla: se copia entera al crear un proyecto, que nace con ellos.
if(EXISTS "${BA_VERSION_DIR}/plugins")
    set(_ba_destinos plugins-python/ejemplos)
    file(GLOB _ba_plantillas LIST_DIRECTORIES true CONFIGURE_DEPENDS RELATIVE "${BA_VERSION_DIR}/plantillas"
        "${BA_VERSION_DIR}/plantillas/*/*")
    foreach(_p IN LISTS _ba_plantillas)
        list(APPEND _ba_destinos "Demos/${_p}/Plugins")
    endforeach()
    foreach(_d IN LISTS _ba_destinos)
        install(DIRECTORY "${BA_VERSION_DIR}/plugins/" DESTINATION "${_d}" COMPONENT bundle
            PATTERN tests EXCLUDE
            PATTERN __pycache__ EXCLUDE
            PATTERN _libs EXCLUDE
            PATTERN datos EXCLUDE)
    endforeach()
endif()
