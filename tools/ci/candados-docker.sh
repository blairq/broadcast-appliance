# shellcheck shell=bash
# ============================================================================
# tools/ci/candados-docker.sh — los candados de las corridas en Docker de esta máquina
# (compilar-en-docker.sh explica cuáles son) y prender y apagar colima
#
# Lo incluyen compilar-en-docker.sh y compilar-en-notebook.sh (sembrar lee una capa: no puede
# hacerlo mientras otra corrida la está escribiendo). Quien lo incluye define ROOT, QUE, MODO,
# log y morir, y pone «trap al_salir EXIT».
# ============================================================================
CANDADOS="${BA_DOCKER_CANDADOS:-$HOME/.cache/broadcast-appliance/docker}"
mkdir -p "$CANDADOS/corridas"

vivo() { [ -n "$1" ] && kill -0 "$1" 2>/dev/null; }
# tomar <carpeta> <qué es>: espera a que esté libre y la toma.
tomar() {
    local c="$1" que="$2" otro avisado=0
    while ! mkdir "$c" 2>/dev/null; do
        otro="$(cat "$c/pid" 2>/dev/null || true)"
        if [ -n "$otro" ] && ! vivo "$otro"; then
            log "$que: era de una corrida que ya no está (pid $otro): lo saco"
            rm -rf "$c"; continue
        fi
        if [ "$avisado" = 0 ]; then
            log "$que: lo tiene otra corrida (pid ${otro:-?}, $(cat "$c/quien" 2>/dev/null || echo '?')): espero"
            avisado=1
        fi
        sleep 5
    done
    echo $$ >"$c/pid"
    echo "$ROOT $QUE $MODO" >"$c/quien"
}
soltar() { [ "$(cat "$1/pid" 2>/dev/null)" = "$$" ] && rm -rf "$1"; return 0; }
# Las otras corridas vivas (las que anotaron su pid en corridas/).
otras_corridas() {
    local f p n=0
    for f in "$CANDADOS"/corridas/*; do
        [ -e "$f" ] || continue
        p="$(basename "$f")"
        [ "$p" = "$$" ] && continue
        if vivo "$p"; then n=$((n + 1)); else rm -f "$f"; fi
    done
    echo "$n"
}

TOMADOS=()
al_salir() {
    rm -f "$CANDADOS/corridas/$$"
    local c
    for c in "${TOMADOS[@]:-}"; do [ -n "$c" ] && soltar "$c"; done
    # Colima: la apaga la última corrida, si la prendió alguna (y no se pidió dejarla).
    tomar "$CANDADOS/colima" "colima"
    if [ -f "$CANDADOS/colima-prendida" ] && [ "$(otras_corridas)" = 0 ]; then
        log "apagando colima (la prendió una corrida y no queda ninguna)"
        colima stop >/dev/null 2>&1 || true
        rm -f "$CANDADOS/colima-prendida"
    fi
    soltar "$CANDADOS/colima"
}

# Colima: si está instalada y apagada, se prende para compilar y se APAGA al terminar la
# última corrida (bien o mal). La VM reserva mucha memoria: dejarla prendida tras un armado
# ayudó a agotar la memoria de la Mac en una prueba de carga (kernel panic del 2026-11-01).
# Si ya estaba prendida, se la deja como estaba. COLIMA_DEJAR=1 no la apaga.
prender_colima() {
    if command -v colima >/dev/null 2>&1; then
        tomar "$CANDADOS/colima" "colima"
        if ! colima status >/dev/null 2>&1; then
            log "prendiendo colima para compilar (se apaga al terminar la última corrida)"
            colima start >/dev/null 2>&1 || { soltar "$CANDADOS/colima"; morir "no se pudo prender colima"; }
            [ "${COLIMA_DEJAR:-0}" = 1 ] || touch "$CANDADOS/colima-prendida"
        fi
        soltar "$CANDADOS/colima"
    fi
}
