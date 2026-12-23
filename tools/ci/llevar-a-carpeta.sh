#!/usr/bin/env bash
# ============================================================================
# tools/ci/llevar-a-carpeta.sh — el bundle de Windows a la carpeta de prueba de esta PC
#
# Desde WSL, a una carpeta de Windows (/mnt/d/…). Copia solo los archivos distintos: de una
# vuelta a la otra son unos pocos ejecutables. No borra nada: en esa carpeta también está lo
# que el programa escribió ahí (Config/, Logs/, Recordings/), y eso no se toca.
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

# Las fechas de NTFS por /mnt no son exactas: se tolera un segundo. El manifest, al final:
# si la copia se corta, el programa ve que lo que hay no es lo que dice.
rsync -rt --modify-window=1 --exclude=/Config/ --exclude=/Logs/ --exclude=/Recordings/ --exclude=/manifest.json \
    --out-format='%n' "$DE/" "$A/" | grep -vc '/$' | sed "s/^/[llevar] archivos copiados: /" || true
# Lo de fábrica de esas carpetas, solo lo que falte.
for c in Config Logs Recordings; do
    mkdir -p "$A/$c"
    if [ -d "$DE/$c" ]; then rsync -rt --ignore-existing "$DE/$c/" "$A/$c/"; fi
done
cp "$DE/manifest.json" "$A/manifest.json"
echo "[llevar] listo: $A"
