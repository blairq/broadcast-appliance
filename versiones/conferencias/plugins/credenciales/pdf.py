"""Un PDF con texto de verdad, sin bibliotecas: letra TrueType adentro, rectángulos, líneas y una imagen.

Las medidas van en milímetros desde arriba a la izquierda y las letras en puntos. Las páginas se
escriben a medida que salen: mil certificados no ocupan memoria.
"""
import struct
import zlib
from pathlib import Path

PT = 72 / 25.4


class Letra:
    """Lo que hace falta de un .ttf: qué dibujo le toca a cada letra y cuánto mide."""

    def __init__(self, archivo: Path):
        self.nombre, self.datos = archivo.stem, archivo.read_bytes()
        d, tablas = self.datos, {}
        for i in range(struct.unpack(">H", d[4:6])[0]):
            clave, _, donde, _ = struct.unpack(">4sIII", d[12 + 16 * i:28 + 16 * i])
            tablas[clave] = donde
        self.em = struct.unpack(">H", d[tablas[b"head"] + 18:tablas[b"head"] + 20])[0]
        self.caja = struct.unpack(">4h", d[tablas[b"head"] + 36:tablas[b"head"] + 44])
        self.sube, self.baja = struct.unpack(">2h", d[tablas[b"hhea"] + 4:tablas[b"hhea"] + 8])
        medidas = struct.unpack(">H", d[tablas[b"hhea"] + 34:tablas[b"hhea"] + 36])[0]
        total = struct.unpack(">H", d[tablas[b"maxp"] + 4:tablas[b"maxp"] + 6])[0]
        h = tablas[b"hmtx"]
        self.anchos = [struct.unpack(">H", d[h + 4 * i:h + 4 * i + 2])[0] for i in range(medidas)]
        self.anchos += [self.anchos[-1]] * (total - medidas)
        self.dibujo = self._cmap(tablas[b"cmap"])

    def _cmap(self, base: int) -> dict:
        d, mapa = self.datos, {}
        for i in range(struct.unpack(">H", d[base + 2:base + 4])[0]):
            t = base + struct.unpack(">I", d[base + 8 + 8 * i:base + 12 + 8 * i])[0]
            formato = struct.unpack(">H", d[t:t + 2])[0]
            if formato == 12:
                for k in range(struct.unpack(">I", d[t + 12:t + 16])[0]):
                    desde, hasta, g = struct.unpack(">III", d[t + 16 + 12 * k:t + 28 + 12 * k])
                    mapa.update((c, g + c - desde) for c in range(desde, hasta + 1))
            elif formato == 4:
                n = struct.unpack(">H", d[t + 6:t + 8])[0] // 2
                fin, ini, mas, cor = (struct.unpack(f">{n}H", d[t + 14 + 2 * n * j + (2 if j else 0):t + 14 + 2 * n * (j + 1) + (2 if j else 0)]) for j in range(4))
                for k in range(n):
                    for c in range(ini[k], min(fin[k], 0xFFFE) + 1):
                        g = c + mas[k]
                        if cor[k]:
                            p = t + 16 + 6 * n + 2 * k + cor[k] + 2 * (c - ini[k])
                            g = struct.unpack(">H", d[p:p + 2])[0]
                            g = g + mas[k] if g else 0
                        if g & 0xFFFF:
                            mapa.setdefault(c, g & 0xFFFF)
        return mapa

    def faltan(self, texto: str) -> str:
        """Las letras de `texto` que esta tipografía no tiene."""
        return "".join(sorted({c for c in texto if ord(c) not in self.dibujo and not c.isspace()}))

    def ancho(self, texto: str, puntos: float) -> float:
        """En milímetros."""
        return sum(self.anchos[self.dibujo.get(ord(c), 0)] for c in texto) * puntos / self.em / PT


def _color(c: str) -> str:
    return " ".join(f"{int(c[i:i + 2], 16) / 255:.3f}" for i in (1, 3, 5))


class Pdf:
    def __init__(self, archivo: Path, ancho: float, alto: float, letras: dict):
        self.ancho, self.alto, self.letras = ancho, alto, letras
        self._f = open(archivo, "wb")
        self._f.write(b"%PDF-1.7\n%\xe2\xe3\xcf\xd3\n")
        self._donde, self._paginas, self._c = {}, [], []
        self._n = 2  # 1: el catálogo; 2: las páginas
        self._usadas = {k: {} for k in letras}
        self._fuentes = {k: self._nuevo() for k in letras}
        self._imagenes = {}

    def _nuevo(self) -> int:
        self._n += 1
        return self._n

    def _objeto(self, n: int, cuerpo: str, datos: bytes = None) -> int:
        self._donde[n] = self._f.tell()
        self._f.write(f"{n} 0 obj\n".encode())
        if datos is None:
            self._f.write(cuerpo.encode())
        else:
            z = zlib.compress(datos)
            self._f.write(f"<<{cuerpo}/Filter/FlateDecode/Length {len(z)}>>\nstream\n".encode() + z + b"\nendstream")
        self._f.write(b"\nendobj\n")
        return n

    # --- Dibujar ------------------------------------------------------------------
    def caja(self, x, y, ancho, alto, color):
        self._c.append(f"{_color(color)} rg {x * PT:.2f} {(self.alto - y - alto) * PT:.2f} {ancho * PT:.2f} {alto * PT:.2f} re f")

    def linea(self, x1, y1, x2, y2, color="#000000", grosor=0.2):
        self._c.append(f"{_color(color)} RG {grosor * PT:.2f} w {x1 * PT:.2f} {(self.alto - y1) * PT:.2f} m {x2 * PT:.2f} {(self.alto - y2) * PT:.2f} l S")

    def texto(self, x, y, texto, letra, puntos, color="#000000", centrado=False):
        """`y` es el renglón donde se apoya la letra."""
        lt = self.letras[letra]
        glifos = [(lt.dibujo.get(ord(c), 0), c) for c in texto]
        self._usadas[letra].update(glifos)
        if centrado:
            x -= lt.ancho(texto, puntos) / 2
        self._c.append(f"BT /{letra} {puntos:.2f} Tf {_color(color)} rg {x * PT:.2f} {(self.alto - y) * PT:.2f} Td <{''.join(f'{g:04x}' for g, _ in glifos)}> Tj ET")

    def imagen(self, archivo, x, y, ancho, alto):
        """Entera adentro del lugar que se le da, centrada. Se guarda una sola vez."""
        if archivo not in self._imagenes:
            from PIL import Image  # viene con el programa; solo si hay un logo
            with Image.open(archivo) as im:
                im = im.convert("RGBA")
                im.thumbnail((1200, 1200))
                sombra = self._objeto(self._nuevo(), f"/Type/XObject/Subtype/Image/Width {im.width}/Height {im.height}/ColorSpace/DeviceGray/BitsPerComponent 8", im.getchannel("A").tobytes())
                n = self._objeto(self._nuevo(), f"/Type/XObject/Subtype/Image/Width {im.width}/Height {im.height}/ColorSpace/DeviceRGB/BitsPerComponent 8/SMask {sombra} 0 R", im.convert("RGB").tobytes())
                self._imagenes[archivo] = (n, im.width / im.height)
        n, forma = self._imagenes[archivo]
        w = min(ancho, alto * forma)
        h = w / forma
        self._c.append(f"q {w * PT:.2f} 0 0 {h * PT:.2f} {(x + (ancho - w) / 2) * PT:.2f} {(self.alto - y - (alto + h) / 2) * PT:.2f} cm /I{n} Do Q")

    def pagina(self):
        """Cierra la página que se venía dibujando."""
        c = self._objeto(self._nuevo(), "", "\n".join(self._c).encode())
        self._c = []
        recursos = "/Font<<" + "".join(f"/{k} {n} 0 R" for k, n in self._fuentes.items()) + ">>/XObject<<" + "".join(f"/I{n} {n} 0 R" for n, _ in self._imagenes.values()) + ">>"
        self._paginas.append(self._objeto(self._nuevo(), f"<</Type/Page/Parent 2 0 R/MediaBox[0 0 {self.ancho * PT:.2f} {self.alto * PT:.2f}]/Resources<<{recursos}>>/Contents {c} 0 R>>"))

    # --- Terminar -----------------------------------------------------------------
    def _fuente(self, clave: str):
        lt, usadas, e = self.letras[clave], self._usadas[clave], 1000 / self.letras[clave].em
        ttf = self._objeto(self._nuevo(), f"/Length1 {len(lt.datos)}", lt.datos)
        caja = " ".join(str(round(v * e)) for v in lt.caja)
        desc = self._objeto(self._nuevo(), f"<</Type/FontDescriptor/FontName/{lt.nombre}/Flags 4/FontBBox[{caja}]/ItalicAngle 0/Ascent {round(lt.sube * e)}/Descent {round(lt.baja * e)}/CapHeight {round(lt.sube * e)}/StemV 80/FontFile2 {ttf} 0 R>>")
        anchos = " ".join(f"{g}[{round(lt.anchos[g] * e)}]" for g in sorted(usadas))
        hija = self._objeto(self._nuevo(), f"<</Type/Font/Subtype/CIDFontType2/BaseFont/{lt.nombre}/CIDSystemInfo<</Registry(Adobe)/Ordering(Identity)/Supplement 0>>/FontDescriptor {desc} 0 R/CIDToGIDMap/Identity/W[{anchos}]>>")
        # Para que se pueda buscar y copiar el texto: a qué letra corresponde cada dibujo, de a cien.
        pares = [f"<{g:04x}><{c.encode('utf-16-be').hex()}>" for g, c in sorted(usadas.items())]
        tramos = "\n".join(f"{len(pares[i:i + 100])} beginbfchar\n" + "\n".join(pares[i:i + 100]) + "\nendbfchar" for i in range(0, len(pares), 100))
        uni = self._objeto(self._nuevo(), "", ("/CIDInit/ProcSet findresource begin 12 dict begin begincmap/CMapName/U def/CMapType 2 def\n1 begincodespacerange<0000><ffff>endcodespacerange\n"
                                               + tramos + "\nendcmap end end").encode())
        self._objeto(self._fuentes[clave], f"<</Type/Font/Subtype/Type0/BaseFont/{lt.nombre}/Encoding/Identity-H/DescendantFonts[{hija} 0 R]/ToUnicode {uni} 0 R>>")

    def cerrar(self):
        for clave in self.letras:
            self._fuente(clave)
        self._objeto(2, f"<</Type/Pages/Count {len(self._paginas)}/Kids[{' '.join(f'{p} 0 R' for p in self._paginas)}]>>")
        self._objeto(1, "<</Type/Catalog/Pages 2 0 R>>")
        tabla = self._f.tell()
        self._f.write(f"xref\n0 {self._n + 1}\n0000000000 65535 f \n".encode())
        for n in range(1, self._n + 1):
            self._f.write(f"{self._donde[n]:010d} 00000 n \n".encode())
        self._f.write(f"trailer\n<</Size {self._n + 1}/Root 1 0 R>>\nstartxref\n{tabla}\n%%EOF\n".encode())
        self._f.close()
