# El asistente de esta versión: versiones/<id>/asistente/<idioma>/ (prompt.md y workflow.json), adentro
# del programa, en qrc:/version/asistente/. Los lee src/app/comun/PromptDeVersion.cpp. Lo incluye
# src/app/CMakeLists.txt. Sin la carpeta (la completa), el asistente usa solo el prompt general.
file(GLOB _ba_asistente CONFIGURE_DEPENDS "${BA_VERSION_DIR}/asistente/*/prompt.md" "${BA_VERSION_DIR}/asistente/*/workflow.json")
if(_ba_asistente)
    qt_add_resources(ba-app "ba_version_asistente" PREFIX "/version" BASE "${BA_VERSION_DIR}" FILES ${_ba_asistente})
endif()
