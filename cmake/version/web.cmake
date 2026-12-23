# La página web propia de la versión (versiones/<id>/web/) → Web/evento/propio. La app la usa en
# vez del sitio general (src/app/evento/PaginaPropia.hpp). Va en una carpeta aparte de assets/web,
# así no importa cuál de las dos se instala primero (la sala, o la parte /MT en Windows).
#
# Las ilustraciones y las letras son las mismas de la ventana (qml/interfaces/inicio): se toman de
# ahí, que es la única copia. tema.css, que las nombra, lo escribe tools/web/temas.py.
if(EXISTS "${BA_VERSION_DIR}/web/portada.html")
    install(DIRECTORY "${BA_VERSION_DIR}/web/" DESTINATION Web/evento/propio COMPONENT bundle)
    set(_ba_web_inicio "${CMAKE_SOURCE_DIR}/src/app/qml/interfaces/inicio")
    file(READ "${BA_VERSION_DIR}/web/tema.css" _ba_web_tema)
    string(REGEX MATCHALL "letras/[A-Za-z0-9-]+\\.ttf" _ba_web_letras "${_ba_web_tema}")
    list(REMOVE_DUPLICATES _ba_web_letras)
    foreach(_f IN LISTS _ba_web_letras)
        string(REPLACE "letras/" "" _f "${_f}")
        install(FILES "${_ba_web_inicio}/${_f}" DESTINATION Web/evento/propio/letras COMPONENT bundle)
    endforeach()
    install(FILES "${_ba_web_inicio}/OFL.txt" DESTINATION Web/evento/propio/letras COMPONENT bundle)
    string(REGEX MATCHALL "img/[a-z0-9-]+\\.jpg" _ba_web_imgs "${_ba_web_tema}")
    file(READ "${BA_VERSION_DIR}/version.json" _ba_web_ver)
    string(JSON _ba_web_oficio GET "${_ba_web_ver}" interfaz)
    foreach(_f IN LISTS _ba_web_imgs)
        string(REPLACE "img/" "" _f "${_f}")
        install(FILES "${_ba_web_inicio}/${_ba_web_oficio}/${_f}" DESTINATION Web/evento/propio/img COMPONENT bundle)
    endforeach()
endif()

# Una página de operador propia (versiones/<id>/control/<pagina>/) → /control/<pagina>/: usa el
# emparejamiento de /control/conexion.js, como la escaleta, y no se ve desde afuera sin él.
if(EXISTS "${BA_VERSION_DIR}/control")
    install(DIRECTORY "${BA_VERSION_DIR}/control/" DESTINATION Web/control COMPONENT bundle)
endif()
