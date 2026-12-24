#!/usr/bin/env bash
# ============================================================================
# tools/ci/llevar-a-carpeta.sh — el bundle de Windows a la carpeta de prueba de esta PC
#
# Desde WSL, a una carpeta de Windows (/mnt/d/…). Copia solo los archivos distintos: de una
# vuelta a la otra son unos pocos ejecutables. No borra nada: en esa carpeta también está lo
# que el programa escribió ahí (Config/, Logs/, Recordings/), y eso no se toca.
#
# Desde WSL, mirar o crear un archivo de Windows es lento y son 10.400 (medido: 13 s solo en
# comparar, 190 s en llenar una carpeta nueva). Por eso:
#   - lo que se llevó la última vez queda anotado de este lado (build/llevado/): si el manifest
#     de la carpeta sigue siendo aquel, se copia lo que cambió desde entonces, sin comparar.
#     BA_LLEVAR_COMPARAR=1 compara todo igual (si alguien tocó la carpeta a mano).
#   - una carpeta nueva parte de otra ya armada, copiada dentro de Windows con robocopy, y se
#     corrigen las diferencias. Sin robocopy o sin otra carpeta, se copia todo como siempre.
#
# Solo a las carpetas de trabajo de las pruebas, nunca a una instalación de verdad.
# BA_CARPETAS_PRUEBA cambia cuáles son (separadas por «:»).
#
# Uso: tools/ci/llevar-a-carpeta.sh <release-win> <carpeta>
# ============================================================================
set -euo pipefail
DE="${1:?uso: $0 <release-win> <carpeta>}"
A="${2:?uso: $0 <release-win> <carpeta>}"
morir() { echo "[llevar] ERROR: $*" >&2; exit 1; }
[ -f "$DE/manifest.json" ] || morir "$DE no es un bundle armado (falta manifest.json)"

A="$(realpath -m "$A")"
permitida=0
IFS=: read -ra PRUEBA <<<"${BA_CARPETAS_PRUEBA:-/mnt/d/ba-prueba-rendimiento:/mnt/d/ba-compilar}"
for p in "${PRUEBA[@]}"; do
    case "$A" in "$(realpath -m "$p")"/?*) permitida=1 ;; esac
done
[ "$permitida" = 1 ] || morir "$A no está en una carpeta de pruebas (${PRUEBA[*]})"
mkdir -p "$A"

# Un .exe abierto no se puede pisar en Windows: se avisa antes de dejar una copia a medias.
for f in "$A"/*.exe "$A"/bin/64bit/*.exe; do
    [ -e "$f" ] || continue
    { : >>"$f"; } 2>/dev/null || morir "$(basename "$f") está abierto en $A: cerrá el programa"
done

DE="${DE%/}"
FUERA=(--exclude=/Config/ --exclude=/Logs/ --exclude=/Recordings/ --exclude=/manifest.json)
ANOTADO="$(dirname "$(realpath "$DE")")/build/llevado/$(printf '%s' "$A" | sha256sum | cut -c1-16)"
mkdir -p "$ANOTADO"
# Una línea por archivo (y por carpeta vacía): tamaño, fecha y ruta. Lo que cambia de una versión del programa
# a otra va además con su huella: baja junto de git, y dos archivos distintos tienen la misma fecha.
PROPIO=()
for c in Demos Web Recursos plugins-python; do [ ! -d "$DE/$c" ] || PROPIO+=("$c"); done
(cd "$DE" && find . \( -path ./Config -o -path ./Logs -o -path ./Recordings -o -path ./manifest.json \) -prune -o \
    \( ! -type d -o -empty \) -printf '%s %T@ %P\n'
 [ ${#PROPIO[@]} = 0 ] || find "${PROPIO[@]}" -type f -print0 | xargs -0r sha256sum | sed 's/^\([^ ]*\)  /\1 = /'
) | LC_ALL=C sort >"$ANOTADO/lista.nueva"

# La carpeta armada más nueva, para partir de ella: al lado de esta o en otra carpeta de pruebas.
vecina() {
    local p
    for p in "$(dirname "$A")" "${PRUEBA[@]}"; do
        find "$(realpath -m "$p")" -mindepth 2 -maxdepth 3 -name manifest.json -type f -printf '%T@ %h\n' 2>/dev/null |
            sort -rn | cut -d' ' -f2- | grep -vxF "$A" | head -1 | grep . && return 0
    done
    return 1
}
sembrar_de_vecina() {
    local v w rc=0 robocopy="${BA_ROBOCOPY:-/mnt/c/Windows/System32/robocopy.exe}"
    [ -x "$robocopy" ] || return 1
    v="$(vecina)" || return 1
    w="$(wslpath -w "$v")" || return 1
    echo "[llevar] carpeta nueva: parte de $v"
    # Sin lo que el programa escribió allá, ni el manifest (va al final).
    "$robocopy" "$w" "$(wslpath -w "$A")" /E /COPY:DAT /DCOPY:T /MT:16 /R:1 /W:1 /NFL /NDL /NJH /NJS /NP \
        /XD "$w\\Config" "$w\\Logs" "$w\\Recordings" /XF "$w\\manifest.json" </dev/null >/dev/null || rc=$?
    # robocopy: de 0 a 7 es que anduvo. Con más, igual sirve lo que haya copiado.
    [ "$rc" -lt 8 ] || echo "[llevar] robocopy terminó con $rc: lo que falte se copia igual" >&2
}

if [ "${BA_LLEVAR_COMPARAR:-0}" != 1 ] && [ -f "$ANOTADO/lista" ] &&
   cmp -s "$ANOTADO/manifest.json" "$A/manifest.json"; then
    LC_ALL=C comm -13 "$ANOTADO/lista" "$ANOTADO/lista.nueva" | cut -d' ' -f3- | sort -u >"$ANOTADO/cambiados"
    rsync -dtI --files-from="$ANOTADO/cambiados" "$DE/" "$A/"
    echo "[llevar] archivos copiados: $(wc -l <"$ANOTADO/cambiados") (sin comparar: la carpeta es la de la última vez)"
else
    BORRAR=()
    # Vacía: se puede sembrar, y borrar lo que la otra tenía de más (también si la vez pasada se
    # cortó a medias). En una que ya tenía algo no se borra nada.
    if [ -z "$(ls -A "$A")" ]; then
        touch "$ANOTADO/sembrando"
        sembrar_de_vecina || rm -f "$ANOTADO/sembrando"
    fi
    [ ! -f "$ANOTADO/sembrando" ] || BORRAR=(--delete)
    # Las fechas de NTFS por /mnt no son exactas: se tolera un segundo.
    rsync -rt --modify-window=1 "${BORRAR[@]}" "${FUERA[@]}" --out-format='%o %n' "$DE/" "$A/" >"$ANOTADO/copiados"
    for c in "${PROPIO[@]}"; do rsync -rtc --out-format='%o %n' "$DE/$c/" "$A/$c/" >>"$ANOTADO/copiados"; done
    echo "[llevar] archivos copiados: $(grep -c '^send .*[^/]$' "$ANOTADO/copiados" || true)"
fi
# Lo de fábrica de esas carpetas, solo lo que falte.
for c in Config Logs Recordings; do
    mkdir -p "$A/$c"
    if [ -d "$DE/$c" ]; then rsync -rt --ignore-existing "$DE/$c/" "$A/$c/"; fi
done
# El manifest, al final: si la copia se corta, el programa ve que lo que hay no es lo que dice
# (y la próxima vuelta no se fía de lo anotado para lo que faltó).
cp "$DE/manifest.json" "$A/manifest.json"
cp "$DE/manifest.json" "$ANOTADO/manifest.json"
mv "$ANOTADO/lista.nueva" "$ANOTADO/lista"
rm -f "$ANOTADO/sembrando"
echo "[llevar] listo: $A"
