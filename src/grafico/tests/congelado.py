"""Un gráfico quieto y después uno que entra animado: el segundo tiene que verse (antes quedaba congelado en su primer cuadro, transparente).

Uso: python3 src/grafico/tests/congelado.py RUTA/ba-grafico   (en Linux sin pantalla, con xvfb-run). Necesita Pillow.
"""
import base64, io, json, subprocess, sys
from PIL import Image

QUIETO = "import QtQuick\nRectangle { width: 64; height: 64; color: 'red' }"
ENTRA = """import QtQuick
Item { width: 64; height: 64
  Rectangle { id: r; anchors.fill: parent; color: 'white'; opacity: 0 }
  NumberAnimation { target: r; property: 'opacity'; running: true; from: 0; to: 1; duration: 300 } }"""
p = subprocess.Popen([sys.argv[1]], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)


def alfas(qml, momentos):
    p.stdin.write(json.dumps({"op": "tira", "fuente": qml, "parametros": {}, "ancho": 64, "alto": 64, "momentos": momentos}) + "\n")
    p.stdin.flush()
    r = json.loads(p.stdout.readline())
    assert r["ok"], r
    return [Image.open(io.BytesIO(base64.b64decode(c["png"]))).convert("RGBA").getpixel((32, 32))[3] for c in r["cuadros"]]


mal = 0
for vuelta in range(3):
    alfas(QUIETO, [0, 33])
    a = alfas(ENTRA, [0, 150, 400])
    bien = a[0] < 30 and 90 < a[1] < 165 and a[2] == 255
    mal += not bien
    print("bien" if bien else "MAL", a)
p.stdin.close()
sys.exit(mal > 0)
