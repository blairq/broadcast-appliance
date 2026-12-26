#!/bin/sh
# tools/diag/medir_reposo.sh — cuánto gasta el programa sin hacer nada (macOS)
#
#   tools/diag/medir_reposo.sh [--caso NOMBRE] [--app RUTA.app] [--veces 3]
#                              [--asentar 60] [--medir 60] [--preparar SCRIPT] [-- args de la app]
#   tools/diag/medir_reposo.sh --resumen CASO...      la tabla, sin medir nada
#
# Abre la .app, espera a que dibuje, la deja quieta `--asentar` segundos en la página
# inicial, mide `--medir` segundos y la cierra; `--veces` veces. Da la mediana y el rango.
#
# LOS DATOS SON PROPIOS: build-reposo/<caso>/datos (BA_DATA_ROOT), nunca los del operador.
# La primera vez se abre y se cierra una vez sin medir: crear los datos y leer todo el
# bundle para el hash es trabajo de una instalación nueva, no del reposo.
# `--preparar SCRIPT DATOS` corre después de eso (dejar un perfil puesto, por ejemplo).
#
# QUÉ MIDE, por proceso del bundle: CPU (en núcleos, de los contadores del sistema: no es
# un muestreo), instrucciones y ciclos (el % de CPU cambia con la frecuencia y el tipo de
# núcleo; las instrucciones no), cambios de contexto, memoria (phys_footprint, la del
# Monitor de Actividad) e hilos. En un build con PERFILAR=1, la CPU por hilo. La GPU es la
# de TODA la máquina (macOS no la da por proceso): sirve para comparar, con lo demás quieto.
#
# Solo cierra lo que abrió: los procesos que corren desde ESA .app.
set -eu
raiz="$(cd "$(dirname "$0")/../.." && pwd)"
[ "$(uname -s)" = Darwin ] || { echo "medir_reposo: solo macOS" >&2; exit 2; }
exec python3 -I "$raiz/tools/diag/medir_reposo.py" "$raiz" "$@"
