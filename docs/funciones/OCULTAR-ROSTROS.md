# Ocultar rostros

Tapa las caras en todo lo que se transmite. Es para cuando hay chicos, o gente que no
dio permiso para salir. La imagen se analiza en la computadora: no se manda a ningún lado, no se
reconoce a nadie y no se estima la edad. Tapa a todos, y quien opera dice qué cámara queda sin tapar.

**No es infalible.** Puede escaparse una cara muy lejana, a oscuras, muy de costado, tapada a medias o cortada por el borde de la imagen.
Baja el riesgo, no reemplaza el permiso de las familias ni mirar la señal antes de salir.

## Qué tapa y qué no

| Lo que sale | Con «Ocultar rostros» |
|---|---|
| Todas las salidas (la principal, la vertical, una segunda) y todos sus destinos | tapado |
| Una salida que se crea después | nace tapada |
| La señal limpia hacia un destino de red | no arranca; si ya salía, se corta y avisa por qué |
| Subir a YouTube (no privado) o a Facebook una grabación sin tapar | no se sube y dice por qué |
| La grabación y la repetición | limpias, salvo que se elija taparlas (rige desde la próxima) |
| El programa en la computadora y las pantallas de la sala | sin tapar |
| Lo que ven los que entraron por el enlace | sin tapar |

Con el emisor aparte, la transmisión y la grabación salen del mismo canal: las dos van tapadas.

## Modos

- **apagado**: no carga nada.
- **listo**: mira y no tapa. Al pasar a «tapar» sale tapado desde el primer cuadro, sin cortar.
- **tapar**: tapa.

Si ya se transmite y la salida no estaba en «listo», la transmisión se corta y vuelve tapada a los
pocos segundos. Conviene dejarla en «listo» al preparar.

La transmisión sale 400 ms más tarde, con su sonido a la par.

Lo que no se controla: una grabación vieja, de cuando no se tapaba, si ahora está elegido tapar también
la grabación; las grabaciones de otros eventos; y un video subido como privado que después se hace público
en YouTube.

## Opciones (`cuidado`, en `Config/salidas.json`)

Es el mismo para todas las salidas: cambiarlo en una lo cambia en las demás. Si un archivo viejo trae uno
distinto en cada salida, vale el más estricto.

| Clave | Valores | Qué hace |
|---|---|---|
| `modo` | `apagado`, `listo`, `tapar` | ver arriba |
| `ver` | lista de fuentes | esas cámaras no se tapan. Si otra cámara va encima, esa parte se tapa |
| `grabacion` | `true`, `false` | tapa también la grabación y la repetición |
| `detalle` | `1`, `2` | con `2` busca además caras lejanas; usa unas cuatro veces más procesador |
| `estilo`, `color` | `pixelar`, `color`; `#RRGGBB` | cómo se ve lo tapado |

Se maneja con la herramienta `ocultar_rostros` (con `salida`), y en QML con
`Studio.salidas.cuidar(id, {modo: "tapar"})`. Cada fila de `Studio.salidas.lista` trae `cuidado`, con lo
elegido y `ahora`: `estado` (`apagado`, `tapando`, `entero`), `caras`, `ms` y `motivo`.

## Si algo falla

Nunca sale limpio por una falla. Si el detector no carga, se traba o no llega a tiempo, se tapa el
cuadro **entero** y el programa avisa por qué. Vuelve solo cuando el detector vuelve a mirar.

## Cómo está hecho

- `src/core/rostros/Ocultar`: decide qué zona tapar en cada cuadro (sigue una cara que se perdió, la
  agranda con el movimiento, tapa hacia atrás dentro de la demora).
- `src/gst-plugins/rostros/baocultar`: el elemento. Demora el video, mira 8 veces por segundo y tapa.
- `src/motor/Cuidado`: el programa tapado sale como otro productor (`video:programa[:id]:cuidado`). El
  limpio no se toca, y sin nadie que lo pida no existe.
- El detector es YuNet (MIT), el mismo de las tarjetas de Rostros, abierto solo para detectar.

## Medidas

En un contenedor de 4 núcleos, 1080p30: con `detalle` 1, 0,14 de un núcleo; con 2, 0,58. Con una cara
de frente, en 1080p, porcentaje de cuadros en que la encontró:

| Alto de la cara | `detalle` 1 | `detalle` 2 |
|---|---|---|
| 60 px o más | 100 % | 100 % |
| 40 px | 75 % | 100 % |
| 30 px | 5 % | 100 % |
| 24 px | 0 % | 80 % |
| 16 px | 0 % | 0 % |

Una cara de 60 px con la quinta parte de la luz se encontró el 95 % de las veces; con la décima, el 45 %.
Son medidas con una foto de dominio público y con ilustraciones: con gente de verdad pueden cambiar.

Pruebas: `test_ocultar`, `test_eventos`, `test_motor_cuidado` y `test_salidas_config`.
