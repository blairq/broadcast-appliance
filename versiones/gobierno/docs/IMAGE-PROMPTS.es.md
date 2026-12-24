[English](IMAGE-PROMPTS.md) · **Español**

# Los prompts de las imágenes

Las ilustraciones de OurCouncil se hicieron con un modelo de imágenes. Estos son los prompts, completos, para repetirlas o hacer otras del mismo estilo. Van en inglés, como se mandaron. Todas las personas son inventadas.

Lo escribe `tools/generar/imagenes.py` de Broadcast Appliance con `assets/imagenes/pedidos.json`: no se edita acá.

## Cómo se hicieron

1. **Portada.** El primer tema, solo con texto, con `gemini-3-pro-image` a 2K.
2. **Retoque**, donde lo hay: la portada otra vez, con ella misma de referencia, con `gemini-nano-banana-2.1`. La retocada es la que está en el programa.
3. **Temas y tarjetas de las plantillas.** Con `gemini-nano-banana-2.1` y la portada terminada de referencia, para que combinen.

El mismo prompt nunca da dos veces la misma imagen.

Imágenes sin prompt propio:

- La de carga (`carga.jpg`) es un recorte de la portada.
- Las cámaras de las capturas son recortes de las portadas y las tarjetas, salvo las de «Imagen de demostración».
- Los modelos son los que el script usa si no se le dice otro. No se guardó un registro de cada pedido.

## OurCouncil

### Portada: recinto

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/recinto.jpg`
- Modelo: `gemini-3-pro-image`. Tamaño: 21:9, 2K. Referencia: ninguna.

```text
Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Very wide 21:9 composition. The left 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the right half and nothing important touches the edges.

Scene: A small council chamber with curved wooden benches: members sit at their seats with microphones, one stands to speak, tall windows and columns behind.

Palette and light: deep blue carpet and dark wood.
```

### Tema: bandera

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/bandera.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (recinto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: pale sky blue and white with a warm light.
```

### Tema: marmol

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/marmol.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (recinto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: white marble and grey, daylight.
```

### Tema: nocturna

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/nocturna.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (recinto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: evening session, dark blue, warm bench lamps.
```

### Tarjeta: sesion-deliberativa

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/plantilla-sesion-deliberativa.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (recinto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Members at curved benches, one stands and speaks at a microphone.
```

### Tarjeta: comision

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/plantilla-comision.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (recinto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Five people around a table with stacks of files.
```

### Tarjeta: audiencia-publica

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/plantilla-audiencia-publica.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (recinto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A neighbor speaks at a lectern in front of officials and the public.
```

### Tarjeta: acto

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/plantilla-acto.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (recinto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An official speaks from a podium outdoors on the steps of a building with columns, a crowd listens.
```

### Tarjeta: blanco

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/plantilla-blanco.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (recinto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty council chamber with a gavel in front.
```
