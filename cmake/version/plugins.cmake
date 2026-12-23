# Los plugins propios de la versión (versiones/<id>/plugins/<plugin>/), adentro de cada una de sus
# plantillas: una plantilla se copia entera al crear un proyecto, así que el proyecto ya nace con ellos.
if(EXISTS "${BA_VERSION_DIR}/plugins")
    file(GLOB _ba_plantillas LIST_DIRECTORIES true CONFIGURE_DEPENDS RELATIVE "${BA_VERSION_DIR}/plantillas"
        "${BA_VERSION_DIR}/plantillas/*/*")
    foreach(_p IN LISTS _ba_plantillas)
        install(DIRECTORY "${BA_VERSION_DIR}/plugins/" DESTINATION "Demos/${_p}/Plugins" COMPONENT bundle
            PATTERN tests EXCLUDE
            PATTERN __pycache__ EXCLUDE)
    endforeach()
endif()
