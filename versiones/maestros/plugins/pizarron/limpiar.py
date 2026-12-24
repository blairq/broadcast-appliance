"""De varias tomas del pizarrón, una foto que se lee: sin quien pasó por delante, derecha y con luz pareja.

Solo numpy. Las fotos entran y salen como (alto, ancho, 3) en uint8.
"""
import numpy as np

ENTERO = [[0.0, 0.0], [1.0, 0.0], [1.0, 1.0], [0.0, 1.0]]
MODOS = ("claro", "papel", "original")


def sin_gente(tomas: list) -> np.ndarray:
    """Lo que está en la mayoría de las tomas: quien se mueve no queda."""
    if len(tomas) == 1:
        return tomas[0]
    pila = np.stack(tomas)
    return np.partition(pila, len(tomas) // 2, axis=0)[len(tomas) // 2]


def esquinas_validas(e) -> list:
    """Cuatro puntos (0 a 1) en orden: arriba a la izquierda, arriba a la derecha, abajo a la derecha, abajo a la izquierda."""
    p = [[min(1.0, max(0.0, float(x))), min(1.0, max(0.0, float(y)))] for x, y in e]
    if len(p) != 4:
        raise ValueError("hacen falta cuatro esquinas")
    giros = []
    for i in range(4):
        (ax, ay), (bx, by), (cx, cy) = p[i], p[(i + 1) % 4], p[(i + 2) % 4]
        giros.append((bx - ax) * (cy - by) - (by - ay) * (cx - bx))
    if min(giros) < 0.002:
        raise ValueError("las esquinas no forman un pizarrón")
    return p


def enderezar(foto: np.ndarray, esquinas) -> np.ndarray:
    esquinas = esquinas_validas(esquinas)
    if np.allclose(esquinas, ENTERO, atol=0.002):
        return foto
    alto, ancho = foto.shape[:2]
    q = np.array(esquinas) * [ancho - 1, alto - 1]
    lado = lambda a, b: float(np.hypot(*(q[a] - q[b])))  # noqa: E731
    w = max(16, min(2560, round(max(lado(0, 1), lado(3, 2)))))
    h = max(16, min(2560, round(max(lado(0, 3), lado(1, 2)))))
    # La homografía que lleva la foto derecha a la foto tomada.
    a, b = [], []
    for (x, y), (u, v) in zip([(0, 0), (w - 1, 0), (w - 1, h - 1), (0, h - 1)], q):
        a += [[x, y, 1, 0, 0, 0, -u * x, -u * y], [0, 0, 0, x, y, 1, -v * x, -v * y]]
        b += [u, v]
    m = np.append(np.linalg.solve(np.array(a, float), np.array(b, float)), 1.0)
    salida = np.empty((h, w, 3), np.uint8)
    x = np.arange(w, dtype=np.float32)
    for desde in range(0, h, 256):  # de a franjas: una foto grande no llena la memoria
        y = np.arange(desde, min(h, desde + 256), dtype=np.float32)[:, None]
        d = m[6] * x + m[7] * y + m[8]
        u = np.clip((m[0] * x + m[1] * y + m[2]) / d, 0, ancho - 1.001)
        v = np.clip((m[3] * x + m[4] * y + m[5]) / d, 0, alto - 1.001)
        iu, iv = u.astype(np.int32), v.astype(np.int32)
        fu, fv = (u - iu)[..., None].astype(np.float32), (v - iv)[..., None].astype(np.float32)
        arriba = foto[iv, iu] * (1 - fu) + foto[iv, iu + 1] * fu
        abajo = foto[iv + 1, iu] * (1 - fu) + foto[iv + 1, iu + 1] * fu
        salida[desde:desde + 256] = (arriba * (1 - fv) + abajo * fv + 0.5).astype(np.uint8)
    return salida


def _borroso(x: np.ndarray, r: int) -> np.ndarray:
    for eje in (0, 1):
        p = np.pad(x, [(r + 1, r) if e == eje else (0, 0) for e in range(x.ndim)], mode="edge")
        c = np.cumsum(p, axis=eje, dtype=np.float64)
        largo = 2 * r + 1
        x = ((np.take(c, range(largo, c.shape[eje]), eje) - np.take(c, range(0, c.shape[eje] - largo), eje)) / largo).astype(np.float32)
    return x


def fondo(foto: np.ndarray) -> np.ndarray:
    """El color del pizarrón vacío en cada lugar, con sus sombras y el reflejo de la ventana."""
    alto, ancho = foto.shape[:2]
    k = max(1, round(max(alto, ancho) / 96))
    filas, cols = max(1, alto // k), max(1, ancho // k)
    trozos = foto[:filas * k, :cols * k].reshape(filas, k, cols, k, 3).transpose(0, 2, 1, 3, 4).reshape(filas, cols, k * k, 3)
    # En un cuadradito, lo escrito es la parte menor: la mediana es el fondo.
    base = np.median(trozos, axis=2).astype(np.float32)
    base = _borroso(base, 3)
    y = np.clip((np.arange(alto) + 0.5) / k - 0.5, 0, filas - 1)
    x = np.clip((np.arange(ancho) + 0.5) / k - 0.5, 0, cols - 1)
    iy, ix = np.minimum(y.astype(int), max(0, filas - 2)), np.minimum(x.astype(int), max(0, cols - 2))
    fy, fx = (y - iy).astype(np.float32)[:, None, None], (x - ix).astype(np.float32)[None, :, None]
    jy, jx = np.minimum(iy + 1, filas - 1), np.minimum(ix + 1, cols - 1)
    return (base[iy][:, ix] * (1 - fx) + base[iy][:, jx] * fx) * (1 - fy) + (base[jy][:, ix] * (1 - fx) + base[jy][:, jx] * fx) * fy


def limpiar(foto: np.ndarray, modo: str = "claro") -> np.ndarray:
    """`claro`: el mismo pizarrón, con la luz pareja y lo escrito más marcado. `papel`: fondo blanco, para
    imprimir sin gastar tinta. `original`: como lo vio la cámara."""
    if modo not in MODOS:
        raise ValueError("modo: " + ", ".join(MODOS))
    if modo == "original":
        return foto
    f = np.maximum(fondo(foto), 4)
    base = np.median(f.reshape(-1, 3), axis=0)
    oscuro = float(base.mean()) < 128
    # La misma luz en todos lados; lo escrito es lo más claro que un pizarrón oscuro o más oscuro que uno blanco.
    parejo = foto * (base.mean() / f.mean(axis=2, keepdims=True))
    trazo = parejo - base
    fuerza = trazo.max(axis=2) if oscuro else -trazo.min(axis=2)
    ruido = float(np.percentile(np.abs(fuerza), 50)) * 3 + 3
    tope = max(ruido * 3, float(np.percentile(fuerza, 99)) * 0.7)
    cuanto = np.clip((fuerza - ruido) / (tope - ruido), 0, 1)[..., None]
    if modo == "papel" and oscuro:
        # La tiza clara pasa a tinta oscura; la de color sigue siendo de su color.
        color = (parejo - parejo.max(axis=2, keepdims=True)) * 1.4
        return np.clip(255 - cuanto * (205 + color.min(axis=2, keepdims=True) * 0.55 - color), 0, 255).astype(np.uint8)
    fuerte = trazo * np.minimum(5.0, 200.0 / np.maximum(fuerza, 40))[..., None] if not oscuro else 235 + (parejo - parejo.max(axis=2, keepdims=True)) - base
    return np.clip((255 if modo == "papel" else base) + fuerte * cuanto, 0, 255).astype(np.uint8)
