# Ocultar rostros

Tapa las caras en todo lo que se transmite. Es para cuando hay chicos, o gente que no
dio permiso para salir. La imagen se analiza en la computadora: no se manda a ningún lado. De fábrica
tapa a todos. Quien opera puede decir qué cámara queda sin tapar, qué personas no se tapan, o que se
tape solo a los chicos.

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

## A quién tapa

Lo elige quien configura la transmisión: en la ventana «Salir en vivo» o en la pieza «Ocultar rostros».

| | Qué hace |
|---|---|
| **A todos** (de fábrica) | tapa toda cara que encuentra. No mira de quién es ni qué edad tiene |
| **Solo a los chicos** | calcula la edad por la cara y deja ver a quien parece adulto sin dudas |
| **Personas que no se tapan** | con cualquiera de los dos, deja ver a quien se marcó, cuando lo reconoce sin dudas |

**«Solo a los chicos» no es confiable para proteger a un chico.** El modelo le da entre 18 y 26 años a un
chico de unos ocho según cómo caiga el recorte. Para compensarlo se pregunta por los 21, se mira cada
cara siete veces con el recorte un poco corrido y vale la peor respuesta; aun así puede dejar ver a uno.
El precio es que también tapa a muchos adultos. Si algún chico no tiene permiso, va «A todos».

Para dejar ver a alguien hacen falta cinco miradas seguidas sin dudas y que la siguiente tampoco las
tenga. Una sola duda lo vuelve a tapar. Se tapa siempre la cara de menos de 60 px de alto, de costado,
cortada por el borde, muy oscura o muy quemada. Si falta un modelo, o la computadora no llega a reconocer a
tiempo, se tapa a todos y `ahora.aviso` dice por qué.

Las personas marcadas son fichas de la libreta de Personas (`Config/personas.json`): sus caras quedan solo
en esta computadora. «Borrar estas caras de la computadora» borra la ficha, la foto y la cara, y al
instante se las vuelve a tapar.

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
| `quienes` | `todos`, `chicos` | a quién se tapa |
| `personas` | lista de ids de Personas | no se tapan cuando se las reconoce sin dudas |
| `ver` | lista de fuentes | esas cámaras no se tapan. Si otra cámara va encima, esa parte se tapa |
| `grabacion` | `true`, `false` | tapa también la grabación y la repetición |
| `detalle` | `1`, `2` | con `2` busca además caras lejanas; usa unas cuatro veces más procesador |
| `estilo`, `color` | `pixelar`, `color`; `#RRGGBB` | cómo se ve lo tapado |

Se maneja con la herramienta `ocultar_rostros` (con `salida`), y en QML con
`Studio.salidas.cuidar(id, {modo: "tapar"})`. Cada fila de `Studio.salidas.lista` trae `cuidado`, con lo
elegido y `ahora`: `estado` (`apagado`, `tapando`, `entero`), `caras`, `a_la_vista`, `ms`, `motivo` y `aviso`.

## Si algo falla

Nunca sale limpio por una falla. Si el detector no carga, se traba o no llega a tiempo, se tapa el
cuadro **entero** y el programa avisa por qué. Vuelve solo cuando el detector vuelve a mirar.

## Cómo está hecho

- `src/core/rostros/Ocultar`: decide qué zona tapar en cada cuadro (sigue una cara que se perdió, la
  agranda con el movimiento, tapa hacia atrás dentro de la demora).
- `src/gst-plugins/rostros/baocultar`: el elemento. Demora el video, mira 8 veces por segundo y tapa.
- `src/motor/Cuidado`: el programa tapado sale como otro productor (`video:programa[:id]:cuidado`). El
  limpio no se toca, y sin nadie que lo pida no existe.
- `src/core/rostros/SeVe`: qué duda hay de que una cara pueda verse. Va en otro hilo: reconocer tarda más
  que encontrar, y si se atrasa quedan tapadas las caras y no el cuadro entero. Usa medio núcleo como mucho.
- Los modelos permiten uso comercial: el detector es YuNet (MIT); quién es, SFace (Apache 2.0); la edad, el
  predictor de dlib (CC0, `third_party/edad-dlib`). Los dos últimos se abren solo si hacen falta.
- La tarjeta «Rostros» de una entrada (`barostros`, estilos `tapar` y `pixelar`) decide con el mismo código,
  pero no demora la imagen: una cara nueva puede verse un instante. Antes tapaba donde la cara había
  estado hasta un quinto de segundo atrás, la soltaba en cuanto se perdía y, si el detector fallaba, no tapaba. Para lo
  que se transmite va siempre «Ocultar rostros».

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
Son medidas con una foto de dominio público y con ilustraciones.

Con gente de verdad, en cuatro videos de adultos (`sample-videos` de Intel, CC BY 4.0), mirando 2.991 caras:

| Video | «A todos»: caras sin tapar | «Solo a los chicos»: adultos a la vista |
|---|---|---|
| Dos personas de cerca | 0 de 1.137 | 36 % |
| Aula, cuatro personas | 0 de 1.330 (16 marcas que resultaron ser manos y sillas) | 21 % |
| Gente caminando, dos videos | 4 de 524, de 14 a 18 px de alto | 1 % |

Con una persona del aula marcada, se la vio el 97 % del tiempo si su cara medía unos 80 px y el 44 % si medía unos 60, y
no se destapó a nadie más. Entre personas distintas el parecido más alto fue 0,49; hace falta 0,52 para empezar a dudar menos.

**«Solo a los chicos» no se midió con chicos.** No se sabe cuántos deja a la vista, y por eso la ventana lo
presenta como no confiable. Tampoco se midió todavía cuánto procesador usa en una notebook.

Se mide con `medir_ocultar` (no se compila de fábrica: `ninja medir_ocultar`), que solo cuenta y no guarda
imágenes ni caras:

    medir_ocultar video.mp4 --quienes todos
    medir_ocultar video.mp4 --quienes chicos --donde si

Pruebas: `test_ocultar`, `test_eventos`, `test_motor_cuidado` y `test_salidas_config`.
