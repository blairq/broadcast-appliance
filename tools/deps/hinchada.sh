#!/usr/bin/env bash
# ============================================================================
# tools/deps/hinchada.sh — hinchada (el probador de carga WebRTC) a extern/hinchada/
#
# Proposito:
#   Lo usan las pruebas de sala y de asamblea (docs/funciones/PRUEBA-SALA.md); el
#   bundle lo lleva en bin/64bit/hinchada/. Es otro proyecto nuestro
#   (https://github.com/broadcast-appliance/hinchada): se compila desde su fuente, en
#   el commit fijado en mk/versiones.mk (HINCHADA_COMMIT; git verifica el contenido).
#
#   macos-arm64     con las herramientas de Xcode
#   linux-x86_64    con clang (libwebrtc solo enlaza con clang)
#   windows-x86_64  desde Linux, con el clang-cl y el CRT/SDK que ya dejó
#                   tools/deps/win-toolchain.sh en extern/ (no se baja otro)
#   linux-aarch64   no hay: su libwebrtc es de x86_64. Se dice y se sigue; CMake lo
#                   marca como faltante (ba_falta).
#
# Queda en extern/hinchada/<plataforma>/ (el programa, cacert.pem, README.md, perfiles/ y
# .sello). Se arma en extern/.build-hinchada, que se borra al terminar.
#
# Uso: tools/deps/hinchada.sh COMMIT [macos-arm64|linux-x86_64|windows-x86_64] [JOBS]
#      (sin plataforma: la del host; idempotente)
# ============================================================================
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
REPO="https://github.com/broadcast-appliance/hinchada"
COMMIT="${1:?falta el commit (HINCHADA_COMMIT, mk/versiones.mk)}"
PLAT="${2:-}"
JOBS="${3:-2}"
# Con qué opciones se compila: al cambiarlas acá, subir el número (si no, «ya estaba»).
RECETA=2
SELLO="$COMMIT receta=$RECETA"

log()   { printf '\033[36m[hinchada]\033[0m %s\n' "$*"; }
morir() { printf '\033[31m[hinchada] ERROR:\033[0m %s\n' "$*" >&2; exit 1; }

if [ -z "$PLAT" ]; then
    case "$(uname -s)-$(uname -m)" in
        Darwin-arm64)                PLAT=macos-arm64 ;;
        Linux-x86_64)                PLAT=linux-x86_64 ;;
        Linux-aarch64 | Linux-arm64) log "SALTEADO en linux-aarch64: hinchada no tiene versión para Linux arm64"; exit 0 ;;
        *) morir "no hay hinchada para $(uname -s)-$(uname -m)" ;;
    esac
fi
EXE=hinchada
case "$PLAT" in
    macos-arm64)    SO=macos ;;
    linux-x86_64)   SO=linux ;;
    windows-x86_64) SO=windows; EXE=hinchada.exe ;;
    *) morir "plataforma desconocida: $PLAT" ;;
esac

OUT="$ROOT/extern/hinchada/$PLAT"
if [ -f "$OUT/$EXE" ] && [ "$(cat "$OUT/.sello" 2>/dev/null)" = "$SELLO" ]; then
    log "$PLAT: ya estaba (${COMMIT:0:7})"
    exit 0
fi

ARGS=()
case "$SO" in
    # El mismo mínimo que el programa (BA_CMAKE_PLATAFORMA): sin esto queda para el macOS de
    # la máquina que compila y no arranca en uno más viejo.
    macos)
        ARGS=(-DCMAKE_OSX_DEPLOYMENT_TARGET=13.3 -DCMAKE_OSX_ARCHITECTURES=arm64) ;;
    linux)
        command -v clang++ >/dev/null || morir "falta clang (en Linux libwebrtc solo enlaza con clang)"
        ARGS=(-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++) ;;
    windows)
        [ -f "$ROOT/extern/msvc/.version" ] || morir "falta el toolchain de Windows (make deps-win-toolchain)"
        ARGS=(-DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/windows-clang-cl.cmake) ;;
esac

B="$ROOT/extern/.build-hinchada/$PLAT"
rm -rf "$B"
mkdir -p "$B" "$ROOT/extern/.downloads"
log "$PLAT: bajando la fuente (${COMMIT:0:7})"
git init -q "$B"
git -C "$B" fetch -q --depth 1 "$REPO" "$COMMIT" || morir "no se pudo bajar $REPO ($COMMIT)"
git -C "$B" -c advice.detachedHead=false checkout -q FETCH_HEAD
[ "$(git -C "$B" rev-parse HEAD)" = "$COMMIT" ] || morir "la fuente bajada no es $COMMIT"

log "$PLAT: compilando"
# Sin las variables del make de afuera (BUILD, JOBS, EXTERN… son de los dos).
env -u MAKEFLAGS -u MAKEOVERRIDES -u MFLAGS make -C "$B" deps SO="$SO" HINCHADA_CACHE="$ROOT/extern/.downloads"
if [ "$SO" = windows ]; then
    # Donde su toolchain los busca. Con -DBA_WIN_LLVM=… no alcanza: CMake no se lo pasa a las
    # pruebas del compilador (try_compile).
    ln -s "$ROOT/extern/toolchain" "$B/extern/toolchain"
    ln -s "$ROOT/extern/msvc" "$B/extern/msvc"
fi
(
    cd "$B"
    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -Wno-dev "${ARGS[@]+"${ARGS[@]}"}"
    cmake --build build -j"$JOBS"
    cmake --install build --prefix "$B/paquete"
)
[ -f "$B/paquete/$EXE" ] || morir "la compilación no dejó $EXE"
echo "${COMMIT:0:7}" >"$B/paquete/VERSION"
echo "$SELLO" >"$B/paquete/.sello"
mkdir -p "$(dirname "$OUT")"
rm -rf "$OUT"
mv "$B/paquete" "$OUT"
rm -rf "$B"
log "$PLAT: listo en extern/hinchada/$PLAT (${COMMIT:0:7})"
