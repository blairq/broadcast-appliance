[English](IMAGE-PROMPTS.md) · **Español**

# Los prompts de las imágenes

Las ilustraciones de OurSummit se hicieron con un modelo de imágenes. Estos son los prompts, completos, para repetirlas o hacer otras del mismo estilo. Van en inglés, como se mandaron. Todas las personas son inventadas.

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

## OurSummit

### Portada: escenario

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/escenario.jpg`
- Modelo: `gemini-3-pro-image`. Tamaño: 9:16, 2K. Referencia: ninguna.

```text
Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Tall 9:16 composition. The top 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the lower half and nothing important touches the edges.

Scene: A speaker on a stage under a clean beam of light talks to a full audience seen from behind, in front of a large screen with soft abstract shapes.

Palette and light: deep teal with a pink accent.
```

### Retoque de la portada: escenario

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/escenario.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la primera versión de la portada.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. The empty top 45 percent becomes the dark upper space of the same theatre, deep teal, with the beam of light fading into it gradually.
```

### Tema: auditorio

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/auditorio.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (escenario).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: dark wood and warm light.
```

### Tema: neon

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/neon.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (escenario).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: almost black with magenta and cyan glow.
```

### Tema: papel

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/papel.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (escenario).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: light cream hall with ink blue shadows.
```

### Tarjeta: conferencia

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/plantilla-conferencia.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (escenario).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A speaker with a hand microphone in front of a full audience.
```

### Tarjeta: panel

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/plantilla-panel.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (escenario).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Four people in armchairs on a stage in conversation.
```

### Tarjeta: webinar

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/plantilla-webinar.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (escenario).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A speaker on a laptop screen, headphones and a cup beside it.
```

### Tarjeta: lanzamiento

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/plantilla-lanzamiento.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (escenario).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A product under a cloth is revealed on a pedestal while photographers' flashes go off.
```

### Tarjeta: blanco

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/plantilla-blanco.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (escenario).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty stage with a single beam of light on a stool.
```
