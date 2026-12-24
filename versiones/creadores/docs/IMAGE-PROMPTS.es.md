[English](IMAGE-PROMPTS.md) · **Español**

# Los prompts de las imágenes

Las ilustraciones de OurShow se hicieron con un modelo de imágenes. Estos son los prompts, completos, para repetirlas o hacer otras del mismo estilo. Van en inglés, como se mandaron. Todas las personas son inventadas.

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

## OurShow

### Portada: estudio

- Archivo: `src/app/qml/interfaces/inicio/Creadores/estudio.jpg`
- Modelo: `gemini-3-pro-image`. Tamaño: 21:9, 2K. Referencia: ninguna.

```text
Playful tactile 3D scene of handmade clay and soft plastic, rounded shapes, studio lighting with glowing colored lights, very detailed materials.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Very wide 21:9 composition. The left 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the right half and nothing important touches the edges.

Scene: A young host laughs into a studio microphone at a desk with a monitor, headphones and a small plant, while a guest sits across the desk.

Palette and light: charcoal room with a pink light.
```

### Retoque de la portada: estudio

- Archivo: `src/app/qml/interfaces/inicio/Creadores/estudio.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la primera versión de la portada.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. The left 45 percent becomes the dark charcoal wall of the same studio, softly lit in pink from the right, out of focus. Show both heads complete, with space above the hair, in the right half.
```

### Tema: arcade

- Archivo: `src/app/qml/interfaces/inicio/Creadores/arcade.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (estudio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: violet and turquoise glow.
```

### Tema: claro

- Archivo: `src/app/qml/interfaces/inicio/Creadores/claro.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (estudio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: bright room, white and soft blue.
```

### Tema: lava

- Archivo: `src/app/qml/interfaces/inicio/Creadores/lava.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (estudio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: dark red and orange light.
```

### Tarjeta: streaming-juegos

- Archivo: `src/app/qml/interfaces/inicio/Creadores/plantilla-streaming-juegos.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (estudio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Playful tactile 3D scene of handmade clay and soft plastic, rounded shapes, studio lighting with glowing colored lights, very detailed materials.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A player with headphones and a controller, excited, lit by the screen.
```

### Tarjeta: entrevista

- Archivo: `src/app/qml/interfaces/inicio/Creadores/plantilla-entrevista.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (estudio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Playful tactile 3D scene of handmade clay and soft plastic, rounded shapes, studio lighting with glowing colored lights, very detailed materials.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Two people laugh across a desk with two studio microphones.
```

### Tarjeta: charla-chat

- Archivo: `src/app/qml/interfaces/inicio/Creadores/plantilla-charla-chat.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (estudio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Playful tactile 3D scene of handmade clay and soft plastic, rounded shapes, studio lighting with glowing colored lights, very detailed materials.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A host waves at the camera while blank speech bubbles float around.
```

### Tarjeta: blanco

- Archivo: `src/app/qml/interfaces/inicio/Creadores/plantilla-blanco.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (estudio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Playful tactile 3D scene of handmade clay and soft plastic, rounded shapes, studio lighting with glowing colored lights, very detailed materials.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty desk with a microphone, headphones and a lamp.
```
