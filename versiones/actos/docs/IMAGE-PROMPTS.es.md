[English](IMAGE-PROMPTS.md) · **Español**

# Los prompts de las imágenes

Las ilustraciones de OurCeremony se hicieron con un modelo de imágenes. Estos son los prompts, completos, para repetirlas o hacer otras del mismo estilo. Van en inglés, como se mandaron. Todas las personas son inventadas.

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

## OurCeremony

### Portada: patio

- Archivo: `src/app/qml/interfaces/inicio/Actos/patio.jpg`
- Modelo: `gemini-3-pro-image`. Tamaño: 9:16, 2K. Referencia: ninguna.

```text
Delicate watercolor with fine loose ink lines on textured paper, luminous and tender, like a beautiful illustrated book.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Tall 9:16 composition. The top 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the lower half and nothing important touches the edges.

Scene: A school graduation in a courtyard: a young graduate walks across a small stage to receive a diploma from a teacher, families seen from behind applaud, plain colored bunting hangs above.

Palette and light: clear sky blue day.
```

### Retoque de la portada: patio

- Archivo: `src/app/qml/interfaces/inicio/Actos/patio.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la primera versión de la portada.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. The empty top 45 percent becomes a deep blue sky painted in watercolor that grows gradually lighter down to the treetops, dark enough for white text.
```

### Tema: otono

- Archivo: `src/app/qml/interfaces/inicio/Actos/otono.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (patio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: autumn afternoon, rust and gold leaves.
```

### Tema: primavera

- Archivo: `src/app/qml/interfaces/inicio/Actos/primavera.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (patio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: fresh green and pink blossom.
```

### Tema: gala

- Archivo: `src/app/qml/interfaces/inicio/Actos/gala.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (patio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: evening, dark navy, warm stage lights.
```

### Tarjeta: acto

- Archivo: `src/app/qml/interfaces/inicio/Actos/plantilla-acto.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (patio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Delicate watercolor with fine loose ink lines on textured paper, luminous and tender, like a beautiful illustrated book.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Children in white school smocks sing together under plain sky blue and white bunting.
```

### Tarjeta: colacion

- Archivo: `src/app/qml/interfaces/inicio/Actos/plantilla-colacion.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (patio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Delicate watercolor with fine loose ink lines on textured paper, luminous and tender, like a beautiful illustrated book.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A smiling graduate in cap and gown holds a rolled diploma, family behind.
```

### Tarjeta: blanco

- Archivo: `src/app/qml/interfaces/inicio/Actos/plantilla-blanco.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (patio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Delicate watercolor with fine loose ink lines on textured paper, luminous and tender, like a beautiful illustrated book.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty small stage with a microphone and a curtain.
```
