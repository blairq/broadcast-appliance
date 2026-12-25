# ============================================================================
# src/motor — el motor de GStreamer (sin libobs)
#
# Biblioteca estática `ba_motor`: reloj del estudio, entradas (lo que era
# ba_gst_fuente, sin OBS), buses de audio (audiomixer) y, después, composición
# y salidas. Ver docs/planes/PLAN-TODO-EN-UNO.md, bloque M.
# ============================================================================

add_library(ba_motor STATIC Piezas.cpp APedido.cpp BancoSr.cpp Reloj.cpp OrigenRed.cpp Trabajos.cpp Memoria.cpp Entrada.cpp Mezcla.cpp Escucha.cpp Composicion.cpp Cuidado.cpp Salidas.cpp RetardoSalida.cpp Vistas.cpp Motor.cpp Mapa.cpp Candado.cpp Capturas.cpp Sondas.cpp ModosVideo.cpp Edad.cpp MedidorCeldas.cpp Prioridad.cpp Fallas.cpp GpuPerdida.cpp)
target_include_directories(ba_motor PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(ba_motor PUBLIC ba_core ba::gstreamer)
# Su header precompilado lleva además <gst/gst.h> (lo incluyen casi todos sus .cpp).
ba_pch(ba_motor gst)
# Capturas: las ventanas de cada sistema (ver Capturas.hpp).
if(APPLE)
    target_sources(ba_motor PRIVATE Capturas_mac.mm Permisos_mac.mm)
    set_source_files_properties(Capturas_mac.mm Permisos_mac.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
    target_link_libraries(ba_motor PUBLIC "-framework AVFoundation" "-framework CoreGraphics" "-framework Foundation")
elseif(WIN32)
    target_link_libraries(ba_motor PUBLIC dwmapi)
endif()

if(BUILD_TESTING OR TRUE)
    add_executable(test_motor tests/test_motor.cpp)
    target_link_libraries(test_motor PRIVATE ba_motor)
    ba_gst_rpath(test_motor "")
    target_compile_definitions(test_motor PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_motor gstbaaudio gstbaipc) # balimitador; baanillosink
    add_test(NAME test_motor COMMAND test_motor)
    set_tests_properties(test_motor PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
    # En la Mac, sin abrir el micrófono de verdad: sin el permiso contestado no vuelve, y el test se colgaba.
    if(APPLE)
        set_tests_properties(test_motor PROPERTIES ENVIRONMENT "BA_SIN_MICROFONO=1")
    endif()
    # El mismo, con el video en la CPU (el camino de Linux, y el de una Mac o Windows cuya GPU
    # no pasa la autoprueba): en la Mac y Windows el de arriba va por la GPU, y lo que difería
    # (lo fijo a 30 cuadros en la CPU) salía recién en la validación de Linux.
    if(APPLE OR WIN32)
        add_test(NAME test_motor_cpu COMMAND test_motor)
        set_tests_properties(test_motor_cpu PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120 ENVIRONMENT "BA_MOTOR_CPU=1;BA_SIN_MICROFONO=1")
    endif()

    # Los plugins de GStreamer que se cargan recién cuando algo los pide.
    add_executable(test_a_pedido tests/test_a_pedido.cpp)
    target_link_libraries(test_a_pedido PRIVATE ba_motor)
    ba_gst_rpath(test_a_pedido "")
    target_compile_definitions(test_a_pedido PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_A_PEDIDO="${CMAKE_SOURCE_DIR}/datos/gst-a-pedido.json")
    add_test(NAME test_a_pedido COMMAND test_a_pedido)
    set_tests_properties(test_a_pedido PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)

    # F1-14: las fallas que inyecta el banco de caos (diag_falla, solo --test).
    add_executable(test_fallas tests/test_fallas.cpp)
    target_link_libraries(test_fallas PRIVATE ba_motor)
    ba_gst_rpath(test_fallas "")
    target_compile_definitions(test_fallas PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}")
    add_test(NAME test_fallas COMMAND test_fallas)
    set_tests_properties(test_fallas PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 30)

    # F3-09: la GPU del video que se pierde (detección, falla inyectada, rearme, CPU).
    add_executable(test_gpu_perdida tests/test_gpu_perdida.cpp)
    target_link_libraries(test_gpu_perdida PRIVATE ba_motor)
    ba_gst_rpath(test_gpu_perdida "")
    target_compile_definitions(test_gpu_perdida PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}")
    add_test(NAME test_gpu_perdida COMMAND test_gpu_perdida)
    set_tests_properties(test_gpu_perdida PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)

    # F3-10: del proceso nuevo al primer cuadro real del programa (< 3 s).
    add_executable(test_motor_arranque tests/test_motor_arranque.cpp)
    target_link_libraries(test_motor_arranque PRIVATE ba_motor)
    ba_gst_rpath(test_motor_arranque "")
    target_compile_definitions(test_motor_arranque PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}")
    add_test(NAME test_motor_arranque COMMAND test_motor_arranque)
    set_tests_properties(test_motor_arranque PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)

    # Reglas puras de una entrada (sin GStreamer): el vigía de datos y el realineo de horas.
    add_executable(test_reglas_entrada tests/test_reglas_entrada.cpp)
    target_include_directories(test_reglas_entrada PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME test_reglas_entrada COMMAND test_reglas_entrada)
    set_tests_properties(test_reglas_entrada PROPERTIES TIMEOUT 10)

    # Cuántos cuadros nuevos muestra cada celda de un mosaico (la grilla de personas): puro.
    add_executable(test_analisis_celdas tests/test_analisis_celdas.cpp)
    target_include_directories(test_analisis_celdas PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(test_analisis_celdas PRIVATE nlohmann_json::nlohmann_json)
    add_test(NAME test_analisis_celdas COMMAND test_analisis_celdas)
    set_tests_properties(test_analisis_celdas PROPERTIES TIMEOUT 10)

    add_executable(test_latencia_estudio tests/test_latencia_estudio.cpp)
    target_link_libraries(test_latencia_estudio PRIVATE ba_motor)
    ba_gst_rpath(test_latencia_estudio "")
    add_test(NAME test_latencia_estudio COMMAND test_latencia_estudio)
    set_tests_properties(test_latencia_estudio PROPERTIES TIMEOUT 30)
    add_executable(test_modos tests/test_modos.cpp)
    target_link_libraries(test_modos PRIVATE ba_motor)
    ba_gst_rpath(test_modos "")
    target_compile_definitions(test_modos PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_DATOS="${CMAKE_CURRENT_SOURCE_DIR}/tests/datos")
    add_test(NAME test_modos COMMAND test_modos)
    set_tests_properties(test_modos PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
    add_executable(test_sondas tests/test_sondas.cpp)
    target_link_libraries(test_sondas PRIVATE ba_motor)
    ba_gst_rpath(test_sondas "")
    target_compile_definitions(test_sondas PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}")
    add_test(NAME test_sondas COMMAND test_sondas)
    set_tests_properties(test_sondas PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)

    add_executable(test_motor_retornos tests/test_motor_retornos.cpp)
    target_link_libraries(test_motor_retornos PRIVATE ba_motor)
    ba_gst_rpath(test_motor_retornos "")
    target_compile_definitions(test_motor_retornos PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_motor_retornos gstbaaudio gstbaipc)
    add_test(NAME test_motor_retornos COMMAND test_motor_retornos)
    set_tests_properties(test_motor_retornos PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)

    # Una entrada con PTZ digital cuya señal se renegocia en el arranque: sigue dando video.
    add_executable(test_entrada_renegocia tests/test_entrada_renegocia.cpp)
    target_link_libraries(test_entrada_renegocia PRIVATE ba_motor)
    ba_gst_rpath(test_entrada_renegocia "")
    target_compile_definitions(test_entrada_renegocia PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_entrada_renegocia gstbafiltros) # baptz
    add_test(NAME test_entrada_renegocia COMMAND test_entrada_renegocia)
    set_tests_properties(test_entrada_renegocia PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)

    # Un archivo con sonido cargado en una escena que no está al aire: arranca igual.
    add_executable(test_medio_sin_uso tests/test_medio_sin_uso.cpp)
    target_link_libraries(test_medio_sin_uso PRIVATE ba_motor)
    ba_gst_rpath(test_medio_sin_uso "")
    target_compile_definitions(test_medio_sin_uso PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_medio_sin_uso gstbafiltros)
    add_test(NAME test_medio_sin_uso COMMAND test_medio_sin_uso)
    set_tests_properties(test_medio_sin_uso PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 90)

    # Una cámara MPEG-TS por red con las horas adelantadas (o que saltan): todos los cuadros al programa.
    add_executable(test_origen_adelantado tests/test_origen_adelantado.cpp)
    target_link_libraries(test_origen_adelantado PRIVATE ba_motor)
    ba_gst_rpath(test_origen_adelantado "")
    target_compile_definitions(test_origen_adelantado PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_origen_adelantado gstbafiltros)
    add_test(NAME test_origen_adelantado COMMAND test_origen_adelantado)
    set_tests_properties(test_origen_adelantado PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)

    # Un lugar vacío en reposo y el audio de un invitado por el lector común (sin hilo propio).
    add_executable(test_motor_reposo tests/test_motor_reposo.cpp)
    target_link_libraries(test_motor_reposo PRIVATE ba_motor)
    ba_gst_rpath(test_motor_reposo "")
    target_compile_definitions(test_motor_reposo PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_motor_reposo gstbaaudio gstbaipc)
    add_test(NAME test_motor_reposo COMMAND test_motor_reposo)
    set_tests_properties(test_motor_reposo PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)

    # Una pieza de GStreamer que no está (intersink fuera del registro): el motor sigue y avisa,
    # y su estado no trae partes en null.
    add_executable(test_motor_falta_pieza tests/test_motor_falta_pieza.cpp)
    target_link_libraries(test_motor_falta_pieza PRIVATE ba_motor)
    ba_gst_rpath(test_motor_falta_pieza "")
    target_compile_definitions(test_motor_falta_pieza PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_motor_falta_pieza gstbaaudio gstbaipc)
    add_test(NAME test_motor_falta_pieza COMMAND test_motor_falta_pieza)
    set_tests_properties(test_motor_falta_pieza PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)

    # Los trabajos de las entradas en pocos hilos compartidos (sin GStreamer).
    add_executable(test_trabajos tests/test_trabajos.cpp)
    target_link_libraries(test_trabajos PRIVATE ba_motor)
    ba_gst_rpath(test_trabajos "")
    add_test(NAME test_trabajos COMMAND test_trabajos)
    set_tests_properties(test_trabajos PROPERTIES TIMEOUT 60)

    # Un lugar vacío no tiene hilos; llegar e irse no deja hilos ni memoria colgados.
    add_executable(test_motor_lugares_vacios tests/test_motor_lugares_vacios.cpp)
    target_link_libraries(test_motor_lugares_vacios PRIVATE ba_motor)
    ba_gst_rpath(test_motor_lugares_vacios "")
    target_compile_definitions(test_motor_lugares_vacios PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_motor_lugares_vacios gstbaaudio gstbaipc)
    add_test(NAME test_motor_lugares_vacios COMMAND test_motor_lugares_vacios)
    set_tests_properties(test_motor_lugares_vacios PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)

    # Los retornos de muchos invitados (baretornos): sin su voz, lineal, sin cortes.
    add_executable(test_motor_mixminus tests/test_motor_mixminus.cpp)
    target_link_libraries(test_motor_mixminus PRIVATE ba_motor)
    ba_gst_rpath(test_motor_mixminus "")
    target_compile_definitions(test_motor_mixminus PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_motor_mixminus gstbaaudio gstbaipc)
    add_test(NAME test_motor_mixminus COMMAND test_motor_mixminus)
    set_tests_properties(test_motor_mixminus PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)

    # El motor no espera a GStreamer con su candado tomado (la foto, el tic de las entradas).
    add_executable(test_motor_sin_esperar tests/test_motor_sin_esperar.cpp)
    target_link_libraries(test_motor_sin_esperar PRIVATE ba_motor)
    ba_gst_rpath(test_motor_sin_esperar "")
    target_compile_definitions(test_motor_sin_esperar PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_motor_sin_esperar gstbaaudio gstbaipc)
    add_test(NAME test_motor_sin_esperar COMMAND test_motor_sin_esperar)
    set_tests_properties(test_motor_sin_esperar PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)

    # Los buses de oído (F2-01, F2-03): pulso sintético → anillo, lazo contra el sello.
    add_executable(test_lazo_latencia tests/test_lazo_latencia.cpp)
    target_link_libraries(test_lazo_latencia PRIVATE ba_motor)
    ba_gst_rpath(test_lazo_latencia "")
    target_compile_definitions(test_lazo_latencia PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_lazo_latencia gstbaaudio gstbaipc)
    add_test(NAME test_lazo_latencia COMMAND test_lazo_latencia)
    set_tests_properties(test_lazo_latencia PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120) # mide latencia en tiempo real (BA_TESTS_TIEMPO_REAL)

    # La voz de muchos invitados (anillos → lector común → mezcladores): el lazo con el reloj de pared.
    add_executable(test_lazo_invitados tests/test_lazo_invitados.cpp)
    target_link_libraries(test_lazo_invitados PRIVATE ba_motor)
    ba_gst_rpath(test_lazo_invitados "")
    target_compile_definitions(test_lazo_invitados PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_lazo_invitados gstbaaudio gstbaipc)
    add_test(NAME test_lazo_invitados COMMAND test_lazo_invitados)
    set_tests_properties(test_lazo_invitados PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120) # mide latencia en tiempo real (BA_TESTS_TIEMPO_REAL)

    add_executable(test_composicion tests/test_composicion.cpp)
    target_link_libraries(test_composicion PRIVATE ba_motor)
    ba_gst_rpath(test_composicion "")
    target_compile_definitions(test_composicion PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_composicion gstbafiltros) # basombra
    add_test(NAME test_composicion COMMAND test_composicion)
    set_tests_properties(test_composicion PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120) # tiempo real con GPU (BA_TESTS_TIEMPO_REAL)

    add_executable(test_capturas tests/test_capturas.cpp)
    target_link_libraries(test_capturas PRIVATE ba_motor)
    ba_gst_rpath(test_capturas "")
    target_compile_definitions(test_capturas PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    if(TARGET gstbacaptura)
        add_dependencies(test_capturas gstbacaptura)
    endif()
    add_test(NAME test_capturas COMMAND test_capturas)
    set_tests_properties(test_capturas PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)

    add_executable(test_salidas tests/test_salidas.cpp)
    target_link_libraries(test_salidas PRIVATE ba_motor)
    ba_gst_rpath(test_salidas "")
    target_compile_definitions(test_salidas PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_salidas gstbaaudio gstbaipc)
    add_test(NAME test_salidas COMMAND test_salidas)
    set_tests_properties(test_salidas PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)

    # El retardo de una transmisión: qué sale y cuándo (sin GStreamer).
    add_executable(test_retardo tests/test_retardo.cpp)
    target_include_directories(test_retardo PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME test_retardo COMMAND test_retardo)
    set_tests_properties(test_retardo PROPERTIES TIMEOUT 30)
    # Los subtítulos dentro del video: lo que decodifica el otro lado (sin GStreamer).
    add_executable(test_subtitulos608 tests/test_subtitulos608.cpp)
    target_include_directories(test_subtitulos608 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME test_subtitulos608 COMMAND test_subtitulos608)
    set_tests_properties(test_subtitulos608 PROPERTIES TIMEOUT 30)
    # Lo mismo con GStreamer: el corte que ve la red al tapar y destapar.
    add_executable(test_retardo_salida tests/test_retardo_salida.cpp)
    target_link_libraries(test_retardo_salida PRIVATE ba_motor)
    ba_gst_rpath(test_retardo_salida "")
    target_compile_definitions(test_retardo_salida PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}")
    add_test(NAME test_retardo_salida COMMAND test_retardo_salida)
    set_tests_properties(test_retardo_salida PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)

    # Las salidas que se rearman solas: el tee (un codificador para todas), el
    # codificador que falla en el aire, el disco que falla, el respaldo de ingest.
    add_executable(test_salidas_fallas tests/test_salidas_fallas.cpp)
    target_link_libraries(test_salidas_fallas PRIVATE ba_motor)
    ba_gst_rpath(test_salidas_fallas "")
    target_compile_definitions(test_salidas_fallas PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_salidas_fallas gstbaaudio gstbaipc)
    add_test(NAME test_salidas_fallas COMMAND test_salidas_fallas)
    set_tests_properties(test_salidas_fallas PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 180)

    add_executable(test_retraso_propio tests/test_retraso_propio.cpp)
    target_link_libraries(test_retraso_propio PRIVATE ba_motor)
    ba_gst_rpath(test_retraso_propio "")
    target_compile_definitions(test_retraso_propio PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}")
    add_test(NAME test_retraso_propio COMMAND test_retraso_propio)
    set_tests_properties(test_retraso_propio PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)

    add_executable(test_motor_app tests/test_motor_app.cpp)
    target_link_libraries(test_motor_app PRIVATE ba_motor)
    ba_gst_rpath(test_motor_app "")
    target_compile_definitions(test_motor_app PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_motor_app gstbaaudio gstbaipc)
    add_test(NAME test_motor_app COMMAND test_motor_app)
    # Mide cuadros en tiempo real (GPU): ver BA_TESTS_TIEMPO_REAL (cmake/BaTestsCache.cmake).
    set_tests_properties(test_motor_app PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)

    # Muchas salidas (docs/planes/PLAN-SALIDAS.md, etapa 1): cada una con su aire y su mezcla.
    add_executable(test_motor_salidas tests/test_motor_salidas.cpp)
    target_link_libraries(test_motor_salidas PRIVATE ba_motor)
    ba_gst_rpath(test_motor_salidas "")
    target_compile_definitions(test_motor_salidas PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_motor_salidas gstbaaudio gstbaipc)
    add_test(NAME test_motor_salidas COMMAND test_motor_salidas)
    set_tests_properties(test_motor_salidas PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120) # tiempo real con GPU (BA_TESTS_TIEMPO_REAL)

    # Ocultar rostros en lo que se publica: nunca sale la cara limpia por una falla (Cuidado).
    if(TARGET gstbarostros)
        add_executable(test_motor_cuidado tests/test_motor_cuidado.cpp)
        target_link_libraries(test_motor_cuidado PRIVATE ba_motor)
        ba_gst_rpath(test_motor_cuidado "")
        target_compile_definitions(test_motor_cuidado PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
            BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins"
            BA_TEST_CARA="${CMAKE_CURRENT_SOURCE_DIR}/tests/datos/cara.jpg"
            BA_TEST_MODELOS="${CMAKE_SOURCE_DIR}/extern/rostros/modelos")
        add_dependencies(test_motor_cuidado gstbaaudio gstbaipc gstbarostros)
        add_test(NAME test_motor_cuidado COMMAND test_motor_cuidado)
        set_tests_properties(test_motor_cuidado PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)
    endif()

    # Pasar de escena sin un cuadro negro, en la vista y en la grabación (Composicion::Corte).
    add_executable(test_motor_cortes tests/test_motor_cortes.cpp)
    target_link_libraries(test_motor_cortes PRIVATE ba_motor)
    ba_gst_rpath(test_motor_cortes "")
    target_compile_definitions(test_motor_cortes PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_motor_cortes gstbaaudio gstbaipc)
    add_test(NAME test_motor_cortes COMMAND test_motor_cortes)
    set_tests_properties(test_motor_cortes PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120) # tiempo real con GPU (BA_TESTS_TIEMPO_REAL)

    # La interfaz nunca espera al motor (docs/planes/PLAN-MOTOR-SIN-ESPERAS.md).
    add_executable(test_motor_sin_esperas tests/test_motor_sin_esperas.cpp)
    target_link_libraries(test_motor_sin_esperas PRIVATE ba_motor)
    ba_gst_rpath(test_motor_sin_esperas "")
    target_compile_definitions(test_motor_sin_esperas PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_motor_sin_esperas gstbaaudio gstbaipc)
    add_test(NAME test_motor_sin_esperas COMMAND test_motor_sin_esperas)
    set_tests_properties(test_motor_sin_esperas PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 180)

    # Cerrar el programa con cámaras de red: sin hilos de SRT vivos al salir del proceso.
    add_executable(test_cierre_camaras_red tests/test_cierre_camaras_red.cpp)
    target_link_libraries(test_cierre_camaras_red PRIVATE ba_motor)
    ba_gst_rpath(test_cierre_camaras_red "")
    target_compile_definitions(test_cierre_camaras_red PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_dependencies(test_cierre_camaras_red gstbaaudio gstbaipc)
    add_test(NAME test_cierre_camaras_red COMMAND test_cierre_camaras_red)
    set_tests_properties(test_cierre_camaras_red PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)

    # Abrir procesos con SRT andando (macOS): la limpieza de libsrt en cada fork() los colgaba.
    add_executable(test_abrir_con_srt tests/test_abrir_con_srt.cpp)
    target_link_libraries(test_abrir_con_srt PRIVATE ba_motor)
    ba_gst_rpath(test_abrir_con_srt "")
    target_compile_definitions(test_abrir_con_srt PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}")
    add_test(NAME test_abrir_con_srt COMMAND test_abrir_con_srt)
    set_tests_properties(test_abrir_con_srt PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)

    # F3-08: los buses de la Matriz en el motor (niveles, pan, mute, placa, entrada virtual).
    add_executable(test_motor_matriz tests/test_motor_matriz.cpp)
    target_link_libraries(test_motor_matriz PRIVATE ba_motor)
    ba_gst_rpath(test_motor_matriz "")
    target_compile_definitions(test_motor_matriz PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}")
    add_test(NAME test_motor_matriz COMMAND test_motor_matriz)
    set_tests_properties(test_motor_matriz PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)

    # Los convertidores de D3D12 de a uno (la caída del heap de las placas). Solo Windows.
    add_executable(test_d3d12_de_a_uno tests/test_d3d12_de_a_uno.cpp)
    target_link_libraries(test_d3d12_de_a_uno PRIVATE ba_motor)
    ba_gst_rpath(test_d3d12_de_a_uno "")
    target_compile_definitions(test_d3d12_de_a_uno PRIVATE BA_TEST_GST_RAIZ="${BA_GST_RAIZ}"
        BA_TEST_GST_PLUGINS="${CMAKE_BINARY_DIR}/src/gst-plugins")
    add_test(NAME test_d3d12_de_a_uno COMMAND test_d3d12_de_a_uno)
    set_tests_properties(test_d3d12_de_a_uno PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)
endif()
