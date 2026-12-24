[English](IMAGE-PROMPTS.md) · **Español**

# Los prompts de las imágenes

Las ilustraciones de OurMatch se hicieron con un modelo de imágenes. Estos son los prompts, completos, para repetirlas o hacer otras del mismo estilo. Van en inglés, como se mandaron. Todas las personas son inventadas.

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

## OurMatch

### Portada: cancha

- Archivo: `src/app/qml/interfaces/inicio/Deportes/cancha.jpg`
- Modelo: `gemini-3-pro-image`. Tamaño: 21:9, 2K. Referencia: ninguna.

```text
Cinematic sports photography: long lens, frozen peak action with a hint of motion blur, dust and sweat, natural light, shallow depth of field.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Very wide 21:9 composition. The left 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the right half and nothing important touches the edges.

Scene: A neighborhood football match at the decisive moment: a player strikes the ball towards the goal and the goalkeeper stretches, with a small stand of families behind. Plain shirts without crests.

Palette and light: green pitch, sunny afternoon.
```

### Retoque de la portada: cancha

- Archivo: `src/app/qml/interfaces/inicio/Deportes/cancha.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la primera versión de la portada.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. Cinematic sports photograph. The left 45 percent is an out-of-focus deep green pitch and trees in shade, dark enough for white text. The striker wears a plain bright yellow shirt and the goalkeeper plain blue, both heads complete with space above, on a vivid green grass pitch in warm afternoon sun, small stand of families behind, in the right half.
```

### Tema: ladrillo

- Archivo: `src/app/qml/interfaces/inicio/Deportes/ladrillo.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (cancha).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: the same moment as a tennis point on an orange clay court.
```

### Tema: azul

- Archivo: `src/app/qml/interfaces/inicio/Deportes/azul.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (cancha).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: the same moment as a hockey match on a blue court.
```

### Tema: estadio

- Archivo: `src/app/qml/interfaces/inicio/Deportes/estadio.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (cancha).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: night match, floodlights and mist.
```

### Tarjeta: deportivo

- Archivo: `src/app/qml/interfaces/inicio/Deportes/plantilla-deportivo.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (cancha).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Cinematic sports photography: long lens, frozen peak action with a hint of motion blur, dust and sweat, natural light, shallow depth of field.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Two players from different teams fight for the ball, close up.
```

### Tarjeta: torneo

- Archivo: `src/app/qml/interfaces/inicio/Deportes/plantilla-torneo.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (cancha).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Cinematic sports photography: long lens, frozen peak action with a hint of motion blur, dust and sweat, natural light, shallow depth of field.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A team lifts a cup and celebrates.
```

### Tarjeta: blanco

- Archivo: `src/app/qml/interfaces/inicio/Deportes/plantilla-blanco.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (cancha).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Cinematic sports photography: long lens, frozen peak action with a hint of motion blur, dust and sweat, natural light, shallow depth of field.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A ball alone on the center spot of an empty pitch at sunrise.
```
