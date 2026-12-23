#!/usr/bin/env bash
# ============================================================================
# tools/ci/compilar-en-notebook.sh — Windows compilado en la PC de pruebas (WSL), sin pasar
# por GitHub y sin ocupar la Mac
#
# Se corre en la Mac. La PC tiene Windows con WSL (Ubuntu 24.04) y se entra por SSH a
# Windows. Adentro de WSL se compila con lo MISMO que en Docker (tools/ci/receta-docker.sh,
# clang-cl) y en las mismas rutas (/trabajo/ba), así que lo compilado en la Mac sirve allá:
#
#   sembrar    copia el árbol ya compilado de una capa de Docker de esta Mac (fuentes, extern/,
#              build/win y release-win, con sus fechas): la primera vuelta de la PC, que son
#              las dependencias y los 1400 objetos, queda en una copia por la red.
#   compilar   manda el commit actual, compila lo que cambió y deja el programa en la
#              carpeta de prueba de la PC, copiando solo los archivos distintos: sin .zip,
#              sin mandarlo por la red y sin descomprimir. Sin tests (SOLO_PROGRAMA=1).
#   versiones  lo mismo con varias versiones especializadas (ids separados por comas): cada
#              una queda en su carpeta, al lado de la de prueba.
#   cortafuegos  permite en el Firewall de Windows los programas de D:\ba-prueba-rendimiento
#              (tools/ci/cortafuegos-notebook.ps1). Lo hacen solas compilar y versiones, al final.
#   parar      corta la compilación en curso. No se pierde nada: `compilar` sigue de ahí.
#   estado     qué hay compilado y si está compilando.
#
# NO compilar en la PC mientras se mide en ella: la compilación usa todos los núcleos.
#
# Uso: BA_NOTEBOOK=usuario@ip tools/ci/compilar-en-notebook.sh sembrar [capa]
#      BA_NOTEBOOK=usuario@ip tools/ci/compilar-en-notebook.sh compilar|parar|estado
#      BA_NOTEBOOK=usuario@ip tools/ci/compilar-en-notebook.sh versiones maestros,iglesias
# Variables:
#   BA_NOTEBOOK_DISTRO   la distribución de WSL (ba-compilar)
#   BA_NOTEBOOK_CARPETA  dónde queda el programa, visto desde WSL
#                        (/mnt/d/ba-prueba-rendimiento/actual). Tiene que estar dentro de
#                        /mnt/d/ba-prueba-rendimiento o /mnt/d/ba-compilar.
#   DIAG_ACOPLES, PERFILAR, SONDAS   como en compilar-en-docker.sh. Que sean los de la capa
#                        sembrada: cambiarlos recompila lo que los mira.
# ============================================================================
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
log() { echo "[notebook] $*" >&2; }
morir() { echo "[notebook] ERROR: $*" >&2; exit 1; }

DISTRO="${BA_NOTEBOOK_DISTRO:-ba-compilar}"
CARPETA="${BA_NOTEBOOK_CARPETA:-/mnt/d/ba-prueba-rendimiento/actual}"
AYUDANTE=/trabajo/notebook.sh

# --- Del lado de WSL ---------------------------------------------------------------
# Va como archivo a /trabajo/notebook.sh y se llama con palabras sueltas: entre el SSH, la
# consola de Windows y wsl.exe, unas comillas no llegan como salieron.
ayudante() {
    cat <<'EOF'
#!/usr/bin/env bash
set -euo pipefail
export DEBIAN_FRONTEND=noninteractive LANG=C.UTF-8 LC_ALL=C.UTF-8
BA=/trabajo/ba
PID=/trabajo/compilando.pid
vivo() { [ -s "$PID" ] && kill -0 "-$(cat "$PID")" 2>/dev/null; }
case "${1:?falta qué hacer}" in
preparar)
    faltan=""
    for p in cmake build-essential pkg-config git curl ca-certificates rsync unzip xz-utils zstd \
             file ccache ninja-build p7zip-full python3 python3-venv libsndfile1-dev libcairo2-dev \
             libx11-dev libxrandr-dev libfreetype-dev libfontconfig-dev libgl-dev; do
        dpkg -s "$p" >/dev/null 2>&1 || faltan="$faltan $p"
    done
    # shellcheck disable=SC2086
    [ -z "$faltan" ] || { apt-get update -q && apt-get install -y -q --no-install-recommends $faltan; }
    git config --global --get-all safe.directory | grep -qxF "$BA" || git config --global --add safe.directory "$BA"
    ;;
libre)
    ! vivo || { echo "ya hay una compilación en curso (parar)" >&2; exit 1; }
    ;;
nueva)
    # sembrar no pisa: lo que hubiera queda al lado, con la fecha, para borrarlo a mano.
    if [ -e "$BA" ]; then mv "$BA" "$BA.$(date +%Y%m%d-%H%M%S)"; fi
    mkdir -p "$BA"
    ;;
recibir) zstd -dc | tar -xpf - -C "$BA" ;;
tablero)
    # Vacía antes: el tar no borra lo que quedó de una copia anterior, y eso iba al programa.
    mkdir -p /tablero-web && find /tablero-web -mindepth 1 -delete
    tar -xpf - -C /tablero-web --exclude='._*'
    ;;
commit) git -C "$BA" rev-parse HEAD 2>/dev/null || true ;;
traer)
    cat >/trabajo/commit.bundle
    git -C "$BA" fetch -q /trabajo/commit.bundle HEAD
    ;;
compilar)
    # compilar <sha> <carpeta> <diag> <perfilar> <sondas> [versiones]
    vivo && { echo "ya hay una compilación en curso (parar)" >&2; exit 1; }
    cd "$BA"
    # Recién copiado, el índice no reconoce los archivos (otros inodos) y checkout -f los
    # reescribiría a todos con fecha nueva: ninja compilaría de cero.
    git update-index -q --refresh || true
    git checkout -q -f "$2"
    # Los ._* de macOS que hayan llegado antes con el tablero: en el manifest, traban el lanzador
    # (Windows no puede guardar uno que se llama «._.»).
    for d in build/win release-win; do
        [ ! -d "$d" ] || find "$d" -name '._*' -type f -print -delete
    done
    mkdir -p /salida
    export SHA="$2" QUE=win LLEVAR_A="$3" DIAG_ACOPLES="$4" PERFILAR="$5" SONDAS="$6" VERSIONES="${7:-}"
    export SOLO_PROGRAMA=1 SIN_CACHE=0 SIMBOLOS=0 CORRIDA="notebook-${2:0:7}" BA_TABLERO_WEB_DIR=/tablero-web
    # Su propio grupo de procesos: `parar` corta make, ninja y los compiladores juntos.
    setsid nice -n 10 bash tools/ci/receta-docker.sh &
    echo $! >"$PID"
    rc=0; wait $! || rc=$?
    : >"$PID"
    exit "$rc"
    ;;
parar)
    if vivo; then kill -TERM "-$(cat "$PID")"; echo "cortada"; else echo "no hay ninguna en curso"; fi
    ;;
estado)
    echo "commit: $(git -C "$BA" log -1 --format='%h %s' 2>/dev/null || echo 'nada sembrado')"
    vivo && echo "compilando" || echo "libre"
    df -h /trabajo | tail -1
    ;;
*) echo "no sé hacer: $1" >&2; exit 2 ;;
esac
EOF
}

# --- Del lado de la Mac --------------------------------------------------------------
en_windows() { ssh -o BatchMode=yes -o ServerAliveInterval=30 "$BA_NOTEBOOK" "$@"; }
# Lo que se le pasa al ayudante no lleva espacios ni comillas (se comprueba antes).
en_wsl() { en_windows "wsl -d $DISTRO -u root -- bash $AYUDANTE $*"; }
instalar_ayudante() {
    en_windows "wsl -d $DISTRO -u root -- mkdir -p /trabajo" </dev/null
    ayudante | en_windows "wsl -d $DISTRO -u root -- tee $AYUDANTE" >/dev/null
    en_wsl preparar </dev/null >&2
}
simple() { case "$1" in *[!A-Za-z0-9._/@,-]*|"") morir "$2: «$1» tiene caracteres que no se pueden pasar" ;; esac; }

sembrar() {
    local capa="$1"
    if [ -z "${DOCKER:-}" ]; then
        if command -v docker >/dev/null 2>&1; then DOCKER=docker
        elif command -v limactl >/dev/null 2>&1; then
            export LIMA_HOME="${LIMA_HOME:-$HOME/.colima/_lima}"
            DOCKER="limactl shell colima sudo docker"
        else morir "no hay docker en esta máquina: sembrar copia de su volumen ba-trabajo"; fi
    fi
    simple "$capa" "la capa"
    # Nadie escribe la capa mientras se copia (y la base tampoco: `make docker-base` espera).
    MODO=sembrar
    # shellcheck source=tools/ci/candados-docker.sh
    . "$ROOT/tools/ci/candados-docker.sh"
    trap al_salir EXIT
    tomar "$CANDADOS/capa-$capa" "la capa $capa"; TOMADOS+=("$CANDADOS/capa-$capa")
    echo $$ >"$CANDADOS/corridas/$$"
    vivo "$(cat "$CANDADOS/base/pid" 2>/dev/null || true)" && morir "se está rehaciendo la base de Docker: probá después"
    prender_colima
    # shellcheck disable=SC2016
    $DOCKER run --rm -v ba-trabajo:/trabajo:ro ba-compilar test -f "/trabajo/capas/$capa/upper/build/win/build.ninja" \
        || morir "la capa «$capa» no tiene Windows compilado (make docker-capas lista las que hay)"
    log "copiando la capa $capa (fuentes, extern/, build/win, release-win) a la PC"
    en_wsl libre </dev/null
    en_wsl nueva </dev/null
    # La capa sobre su base, las dos de solo lectura. --format=posix guarda las fechas con
    # nanosegundos: con ellas ninja ve que está todo compilado.
    # shellcheck disable=SC2086
    $DOCKER run --rm --privileged -v ba-trabajo:/trabajo:ro ba-compilar bash -c '
        set -euo pipefail
        mkdir -p /m && mount -t overlay overlay -o "ro,lowerdir=/trabajo/capas/$1/upper:/trabajo/base" /m
        cd /m && tar --format=posix --exclude=./build/win/wineprefix --exclude=./build/win/wine-logs \
            --exclude=./dist --exclude=./release --exclude=./extern/.build-\* -cf - \
            $(find . -mindepth 1 -maxdepth 1 ! -name build ! -name dist ! -name release) ./build/win |
            zstd -T0 -1 -c' _ "$capa" | en_wsl recibir
    mandar_tablero
    en_wsl estado </dev/null
    log "listo: ahora, tools/ci/compilar-en-notebook.sh compilar"
}

mandar_tablero() {
    local t
    t="$ROOT/build-tablero-web/salida"
    [ -f "$t/ba-tablero.wasm" ] || t="$(cd "$(git -C "$ROOT" rev-parse --path-format=absolute --git-common-dir)/.." && pwd)/build-tablero-web/salida"
    [ -f "$t/ba-tablero.wasm" ] || morir "falta el tablero web ($t): make tablero-web"
    # Sin los ._* que el tar de macOS agrega con los atributos de cada archivo: irían al programa.
    COPYFILE_DISABLE=1 tar -C "$t" -cf - . | en_wsl tablero
}

# Para que Windows no pregunte por cada programa nuevo. Pedido por el dueño de la PC, y solo para
# esa carpeta.
cortafuegos() {
    en_windows "wsl -d $DISTRO -u root -- tee /mnt/d/ba-prueba-rendimiento/cortafuegos-notebook.ps1" \
        <"$ROOT/tools/ci/cortafuegos-notebook.ps1" >/dev/null &&
        en_windows 'powershell -NoProfile -ExecutionPolicy Bypass -File D:\ba-prueba-rendimiento\cortafuegos-notebook.ps1' </dev/null
}

compilar() {
    local sha alla t0 rc=0 versiones="${1:-}"
    simple "$CARPETA" "BA_NOTEBOOK_CARPETA"
    [ -z "$(git -C "$ROOT" status --porcelain --untracked-files=no)" ] || morir "hay cambios sin commitear: se compila un commit"
    sha="$(git -C "$ROOT" rev-parse HEAD)"
    t0=$(date +%s)
    en_wsl libre </dev/null
    alla="$(en_wsl commit </dev/null | tr -d '\r\n')"
    [ -n "$alla" ] || morir "la PC no tiene nada sembrado: primero, $0 sembrar"
    if [ "$alla" != "$sha" ]; then
        # Solo los commits que le faltan; si no comparte historia con esto, la rama entera.
        if git -C "$ROOT" cat-file -e "$alla^{commit}" 2>/dev/null &&
           [ -n "$(git -C "$ROOT" rev-list -1 "$alla..$sha")" ]; then
            git -C "$ROOT" bundle create -q - HEAD "^$alla" | en_wsl traer
        else
            git -C "$ROOT" bundle create -q - HEAD | en_wsl traer
        fi
    fi
    mandar_tablero
    log "compilando $(git -C "$ROOT" rev-parse --short HEAD) en la PC, a $CARPETA"
    en_wsl compilar "$sha" "$CARPETA" "${DIAG_ACOPLES:-1}" "${PERFILAR:-0}" "${SONDAS:-0}" "$versiones" </dev/null || rc=$?
    # Aunque una versión haya fallado: las otras ya están en su carpeta.
    case "$CARPETA" in
    /mnt/d/ba-prueba-rendimiento/*) cortafuegos || log "no se pudieron poner las reglas del Firewall de Windows" ;;
    esac
    [ "$rc" = 0 ] || return "$rc"
    log "listo en $(($(date +%s) - t0)) s"
}

QUE="${1:-}"
case "$QUE" in
sembrar | compilar | versiones | cortafuegos | parar | estado) ;;
ayudante) ayudante; exit 0 ;; # para revisarlo
*) morir "uso: BA_NOTEBOOK=usuario@ip $0 sembrar [capa] | compilar | versiones <id,id> | cortafuegos | parar | estado" ;;
esac
: "${BA_NOTEBOOK:?falta BA_NOTEBOOK=usuario@ip (el SSH de Windows de la PC de pruebas)}"
simple "$BA_NOTEBOOK" BA_NOTEBOOK
simple "$DISTRO" BA_NOTEBOOK_DISTRO
instalar_ayudante
case "$QUE" in
sembrar) sembrar "${2:-$(basename "$ROOT")-win}" ;;
compilar) compilar ;;
cortafuegos) cortafuegos ;;
versiones) simple "${2:-}" "los ids de las versiones"; compilar "$2" ;;
*) en_wsl "$QUE" </dev/null ;;
esac
