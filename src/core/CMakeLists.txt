# ============================================================================
# src/core — `ba_core` (núcleo, SIN Qt)
#
# Es la pieza testeable por unidad (spec §9, §14). No depende de Qt, por lo
# que debe compilar en Windows/MSVC Y en Linux (gcc/clang) para
# poder correr sus unit tests en el desarrollo local.
#
# Los sources los aportan los agentes del núcleo; aquí solo se descubren con
# file(GLOB_RECURSE ... CONFIGURE_DEPENDS) para no nombrar archivos.
#
# Los unit tests viven en src/core/tests/test_*.cpp: cada uno se compila como
# un ejecutable que enlaza `ba_core` y se registra como un test de CTest.
# ============================================================================

# --- Sources del núcleo -----------------------------------------------------
# CONFIGURE_DEPENDS hace que CMake re-ejecute el glob al generar, de modo que
# los archivos que vayan agregando los agentes se detecten sin reconfigurar a
# mano.
file(GLOB_RECURSE BA_CORE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cxx"
    "${CMAKE_CURRENT_SOURCE_DIR}/*.cc"
)

# Excluir los unit tests del propio lib: son ejecutables, no parte de la lib.
list(FILTER BA_CORE_SOURCES EXCLUDE REGEX ".*/tests/.*")
# El lector de códigos de barras (zxing-cpp) es otra biblioteca, `ba_codigos`
# (abajo): el launcher y el gateway enlazan ba_core y no leen códigos.
list(FILTER BA_CORE_SOURCES EXCLUDE REGEX ".*/documentos/lector/.*")

# --- Capa de plataforma (`platform/`) ----------------------------------------
# Cada interfaz de `ba::platform` tiene una implementacion por sistema, elegida
# por SUFIJO de archivo y no por #ifdef en la logica:
#   *_win.cpp   -> Windows
#   *_posix.cpp -> Linux y macOS (lo comun a POSIX)
#   *_linux.cpp -> solo Linux
#   *_mac.cpp / *_mac.mm -> solo macOS
# Los archivos sin sufijo (p. ej. Paths.cpp) son comunes a todas.
file(GLOB BA_CORE_PLATFORM_MM CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/platform/*_mac.mm")
if(WIN32)
    list(FILTER BA_CORE_SOURCES EXCLUDE REGEX ".*/platform/.*_(posix|linux|mac)\\.cpp$")
elseif(APPLE)
    list(FILTER BA_CORE_SOURCES EXCLUDE REGEX ".*/platform/.*_(win|linux)\\.cpp$")
    list(APPEND BA_CORE_SOURCES ${BA_CORE_PLATFORM_MM})
else()
    list(FILTER BA_CORE_SOURCES EXCLUDE REGEX ".*/platform/.*_(win|mac)\\.cpp$")
endif()

# Saneamiento: si no hay sources todavía (otros agentes aún no los escribieron)
# creamos un placeholder mínimo para que el target configure y compile.
if(NOT BA_CORE_SOURCES)
    message(STATUS "ba_core: sin sources propios todavía; usando placeholder para que el target configure")
    set(BA_CORE_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/placeholder.cpp")
endif()

# Generador de QR con estilo (qr/Qr.cpp): qrcodegen vive en third_party y lo
# comparten el nucleo y el gateway. Un solo generador para todo el sistema,
# porque el mismo QR sale por la pantalla, por un televisor y por un archivo.
set(BA_QRCODEGEN "${CMAKE_SOURCE_DIR}/third_party/qrcodegen")
list(APPEND BA_CORE_SOURCES "${BA_QRCODEGEN}/qrcodegen.cpp")

# --- Reconocimiento de rostros (opcional) ------------------------------------
# Solo si estan los modelos y el runtime vendoreados (`make deps-rostros`).
# Sin eso, el nucleo compila igual y el resto del sistema no se entera: esto
# agrega una capacidad, no es un cimiento.
set(BA_ROSTROS_DIR "${CMAKE_SOURCE_DIR}/extern/rostros")
set(BA_HAVE_ROSTROS OFF)
# El runtime de ESTA plataforma (cmake/BaOnnxRuntime.cmake); los modelos, de
# extern/rostros (son los mismos en todas).
if(BA_HAVE_ORT AND EXISTS "${BA_ROSTROS_DIR}/modelos/yunet.onnx")
    set(BA_HAVE_ROSTROS ON)
    # El de edad viaja en el repositorio (third_party/edad-dlib); los otros los baja `make deps-rostros`.
    configure_file("${CMAKE_SOURCE_DIR}/third_party/edad-dlib/edad.onnx" "${BA_ROSTROS_DIR}/modelos/edad.onnx" COPYONLY)
else()
    list(FILTER BA_CORE_SOURCES EXCLUDE REGEX ".*/rostros/(Rostros|Personas|SeVe)\\.cpp$") # Ocultar.cpp no los necesita
endif()

add_library(ba_core STATIC ${BA_CORE_SOURCES})
# El build que mide (ver el CMakeLists raíz): solo este archivo lo sabe.
if(BA_PERFILAR)
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/diag/Perfil.cpp" PROPERTIES COMPILE_DEFINITIONS BA_PERFILAR=1)
endif()
# El nombre y la ventana de esta versión (cmake/BaVersion.cmake): solo este archivo lo sabe.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/programa/Programa.cpp" PROPERTIES
                            INCLUDE_DIRECTORIES "${CMAKE_BINARY_DIR}/generado")
# Los módulos que esta versión no trae (cmake/BaModulos.cmake): solo este archivo lo sabe.
if(BA_MODULOS_EXCLUIDOS)
    string(REPLACE ";" "," _ba_excluidos "${BA_MODULOS_EXCLUIDOS}")
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/modulos/Modulos.cpp" PROPERTIES
                                COMPILE_DEFINITIONS "BA_MODULOS_EXCLUIDOS=\"${_ba_excluidos}\"")
endif()
# El detector de acoples (ver el CMakeLists raíz): PUBLIC, así lo ven todos los que usan
# BA_ACOPLE (la app, el motor, el gateway, los tests). Sin la opción no se define: el
# detector no se compila y BA_ACOPLE queda en ((void)0) (diag/Acoples.hpp).
if(BA_DIAG_ACOPLES)
    target_compile_definitions(ba_core PUBLIC BA_DIAG_ACOPLES=1)
endif()
# Las sondas del camino de los cuadros (ver el CMakeLists raíz y diag/SondasCuadros.hpp):
# PUBLIC (cambian campos de structs que ven varios módulos): todo el programa con o sin ellas.
if(BA_SONDAS_CUADROS)
    target_compile_definitions(ba_core PUBLIC BA_SONDAS_CUADROS=1)
endif()
if(BA_HAVE_ROSTROS)
    target_include_directories(ba_core PUBLIC "${BA_ORT_DIR}/include")
    target_link_libraries(ba_core PUBLIC "${BA_ORT_LIB}")
    target_compile_definitions(ba_core PUBLIC BA_HAVE_ROSTROS=1)
    # La biblioteca viaja en el bundle, como todo lo demas.
    # (en Windows, con DirectML.dll)
    install(FILES ${BA_ORT_RUNTIME} DESTINATION bin/64bit)
    install(DIRECTORY "${BA_ROSTROS_DIR}/modelos/" DESTINATION data/rostros FILES_MATCHING PATTERN "*.onnx")
    install(FILES "${BA_ORT_DIR}/LICENSE" DESTINATION data/licencias
            RENAME onnxruntime-MIT.txt OPTIONAL)
    install(FILES "${CMAKE_SOURCE_DIR}/third_party/edad-dlib/LICENSE" DESTINATION data/licencias RENAME edad-dlib-CC0.txt)
endif()
target_include_directories(ba_core PUBLIC "${BA_QRCODEGEN}")

# Incluye públicos: los headers de ba_core se consumen desde tests y desde
# launcher/app/gateway.
target_include_directories(ba_core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}"
)

# El núcleo no enlaza Qt (spec §1.7). Solo std + las deps de
# terceros que se declaran en el root (FetchContent). En MSVC hereda los flags
# /MD del root; el launcher se pasa a /MT solo para él.
#   - mbedtls: PRIVATE porque ningún header de ba_core expone tipos de mbedtls.
#   - nlohmann_json: PUBLIC por si un header expone nlohmann::json (header-only,
#     barato propagarlo).
#   - samplerate (libsamplerate): PRIVATE porque Resampler.hpp declara
#     `SRC_STATE*` como opaca (struct SRC_STATE;), de modo que ningún header de
#     ba_core expone tipos de libsamplerate. El include de <samplerate.h> vive
#     solo en Resampler.cpp.
#   - argon2 (referencia P-H-C): PRIVATE porque SecretsStore.hpp NO expone
#     tipos de argon2 (solo usa std::string/std::size_t); el include de
#     <argon2.h> vive solo en SecretsStore.cpp. KDF Argon2id de secrets.json
#     (spec §12, D7).
# -fPIC: `ba_core` es estatica; con codigo independiente de posicion se puede
# enlazar tambien desde una biblioteca COMPARTIDA (un plugin), sin el error
# "can not be used when making a shared object".
set_target_properties(ba_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_link_libraries(ba_core PRIVATE mbedcrypto mbedx509 mbedtls)
target_link_libraries(ba_core PUBLIC nlohmann_json::nlohmann_json)
target_link_libraries(ba_core PRIVATE samplerate)
target_link_libraries(ba_core PRIVATE argon2)

# Bibliotecas del sistema que usa `ba::platform`.
#   Windows: advapi32 (tokens, SIDs y descriptores de seguridad de los pipes).
#   Linux: pthread (hilos de std::thread, explicito por glibc < 2.34).
if(WIN32)
    target_link_libraries(ba_core PUBLIC advapi32)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(ba_core PUBLIC Threads::Threads)
endif()
# platform/Energia: que la máquina no se duerma con el programa abierto.
#   macOS: IOKit (aserciones de energía) y Foundation (NSProcessInfo, sin App Nap).
#   Linux: dlopen de libdbus-1 (de la base del sistema; no se enlaza).
if(APPLE)
    target_link_libraries(ba_core PUBLIC "-framework IOKit" "-framework Foundation")
elseif(UNIX)
    target_link_libraries(ba_core PUBLIC ${CMAKE_DL_LIBS})
endif()


# --- Idiomas (ba::i18n, docs/planes/PLAN-I18N.md) -----------------------------
# Un idioma son archivos: su perfil (assets/idiomas/<código>.json) y su catálogo,
# que sale de i18n/ba_<código>.ts con tools/i18n/ts-a-json.py (un JSON que leen el
# núcleo, la interfaz y la web). Sin lrelease: solo hace falta un Python en la máquina
# que compila (también en Docker). Al bundle: data/idiomas y data/i18n.
find_program(BA_PYTHON_HOST NAMES python3 python)
file(GLOB BA_I18N_TS CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/i18n/ba_*.ts")
set(BA_I18N_CATALOGOS "${CMAKE_BINARY_DIR}/i18n")
if(NOT BA_PYTHON_HOST)
    ba_falta("Idiomas (catálogos de traducción)" "no hay python3 para tools/i18n/ts-a-json.py")
elseif(BA_I18N_TS)
    set(_ba_i18n_json "")
    foreach(_ts ${BA_I18N_TS})
        get_filename_component(_n "${_ts}" NAME_WE)
        string(SUBSTRING "${_n}" 3 -1 _codigo)
        list(APPEND _ba_i18n_json "${BA_I18N_CATALOGOS}/${_codigo}.json")
    endforeach()
    add_custom_command(OUTPUT ${_ba_i18n_json}
        COMMAND "${BA_PYTHON_HOST}" -I "${CMAKE_SOURCE_DIR}/tools/i18n/ts-a-json.py" "${BA_I18N_CATALOGOS}" ${BA_I18N_TS}
        DEPENDS ${BA_I18N_TS} "${CMAKE_SOURCE_DIR}/tools/i18n/ts-a-json.py"
        COMMENT "Catálogos de idiomas (i18n/*.ts)" VERBATIM)
    add_custom_target(ba_i18n_catalogos ALL DEPENDS ${_ba_i18n_json})
    add_dependencies(ba_core ba_i18n_catalogos)
    install(FILES ${_ba_i18n_json} DESTINATION data/i18n COMPONENT bundle)
endif()
# Los perfiles y la carpeta de cada idioma (prompts, ayuda, guías: ba::i18n::archivo).
install(DIRECTORY "${CMAKE_SOURCE_DIR}/assets/idiomas/" DESTINATION data/idiomas COMPONENT bundle)
# Corriendo desde la compilación (tests, ba-app del build): los de acá.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/i18n/I18n.cpp" PROPERTIES COMPILE_DEFINITIONS
    "BA_I18N_DEV_PERFILES=\"${CMAKE_SOURCE_DIR}/assets/idiomas\";BA_I18N_DEV_CATALOGOS=\"${BA_I18N_CATALOGOS}\"")

# --- Unit tests de ba_core (CTest) ------------------------------------------
# Cada test_*.cpp en src/core/tests/ se convierte en un ejecutable que enlaza
# ba_core y se registra con add_test. No hay framework externo: cada test es
# un main() que devuelve 0 si pasa y != 0 si falla (lo definen los agentes).
file(GLOB_RECURSE BA_CORE_TESTS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_*.cpp"
)
# Sin el runtime de rostros, su codigo no esta en ba_core: su test tampoco.
if(NOT BA_HAVE_ROSTROS)
    list(FILTER BA_CORE_TESTS EXCLUDE REGEX ".*/test_rostros\\.cpp$")
endif()
# El del lector de códigos enlaza `ba_codigos`: se registra aparte, abajo.
list(FILTER BA_CORE_TESTS EXCLUDE REGEX ".*/test_codigos\\.cpp$")

foreach(test_source ${BA_CORE_TESTS})
    get_filename_component(test_name ${test_source} NAME_WE)
    add_executable(${test_name} ${test_source})
    target_link_libraries(${test_name} PRIVATE ba_core)
    add_test(NAME ${test_name} COMMAND ${test_name})
    # Codigo 77 = "saltado", no "pasado". Sin esto, un test que imprime SKIP y
    # devuelve 0 lo contaba CTest como PASS, y el verde tapaba que caminos
    # enteros (libwebrtc, el motor) no se ejercitaban nunca.
    set_tests_properties(${test_name} PROPERTIES SKIP_RETURN_CODE 77)
endforeach()
# Que cada herramienta que declara un módulo exista en el inventario (RutasPrueba.h).
target_compile_definitions(test_modulos PRIVATE BA_PRUEBA_FUENTES="${CMAKE_SOURCE_DIR}")
if(COMMAND ba_test_entradas)
    ba_test_entradas(test_modulos "${CMAKE_SOURCE_DIR}/docs/mcp.json")
endif()

# --- Lector de códigos de barras (`ba_codigos`, zxing-cpp) -------------------
# documentos/lector: leer el PDF417 del DNI (y QR, DataMatrix…) de un cuadro.
# zxing lo trae cmake/BaZxing.cmake (fuera del sub-build /MT de Windows); sin él
# ya frenó la configuración (ba_falta). Lo enlaza ba-app.
if(BA_HAVE_CODIGOS AND NOT BA_WIN_STATIC_PART)
    add_library(ba_codigos STATIC "${CMAKE_CURRENT_SOURCE_DIR}/documentos/lector/LectorCodigos.cpp")
    set_target_properties(ba_codigos PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_link_libraries(ba_codigos PUBLIC ba_core PRIVATE ZXing::ZXing)
    target_compile_definitions(ba_codigos PUBLIC BA_HAVE_CODIGOS=1)
    add_executable(test_codigos "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_codigos.cpp")
    target_link_libraries(test_codigos PRIVATE ba_codigos)
    add_test(NAME test_codigos COMMAND test_codigos)
endif()

# --- Instalación ------------------------------------------------------------
# ba_core es estática y se enlaza dentro de los ejecutables/DLLs propias; no se
# instala como artefacto suelto. (Los headers tampoco: son internos.)
