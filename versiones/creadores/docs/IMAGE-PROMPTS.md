**English** · [Español](IMAGE-PROMPTS.es.md)

# Image prompts

The illustrations of OurShow were made with an image model. These are the prompts, complete, to repeat them or to make others in the same style. All the people are invented.

Written by `tools/generar/imagenes.py` of Broadcast Appliance from `assets/imagenes/pedidos.json`: do not edit it here.

## How they were made

1. **Cover.** The first theme, from text alone, with `gemini-3-pro-image` at 2K.
2. **Retouch**, where there is one: the cover again, with itself as the reference, with `gemini-nano-banana-2.1`. The retouched picture is the one in the program.
3. **Themes and template cards.** With `gemini-nano-banana-2.1` and the finished cover as the reference, so that they match.

The same prompt never gives exactly the same picture twice.

Pictures with no prompt of their own:

- The loading picture (`carga.jpg`) is a crop of the cover.
- The cameras in the screenshots are crops of the covers and the cards, except the ones under “Demo pictures”.
- The models are the ones the script uses by default. No record was kept of each request.

## OurShow

### Cover: estudio

- File: `src/app/qml/interfaces/inicio/Creadores/estudio.jpg`
- Model: `gemini-3-pro-image`. Size: 21:9, 2K. Reference: none.

```text
Playful tactile 3D scene of handmade clay and soft plastic, rounded shapes, studio lighting with glowing colored lights, very detailed materials.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Very wide 21:9 composition. The left 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the right half and nothing important touches the edges.

Scene: A young host laughs into a studio microphone at a desk with a monitor, headphones and a small plant, while a guest sits across the desk.

Palette and light: charcoal room with a pink light.
```

### Retouch of the cover: estudio

- File: `src/app/qml/interfaces/inicio/Creadores/estudio.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the first version of the cover.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. The left 45 percent becomes the dark charcoal wall of the same studio, softly lit in pink from the right, out of focus. Show both heads complete, with space above the hair, in the right half.
```

### Theme: arcade

- File: `src/app/qml/interfaces/inicio/Creadores/arcade.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the cover (estudio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: violet and turquoise glow.
```

### Theme: claro

- File: `src/app/qml/interfaces/inicio/Creadores/claro.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the cover (estudio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: bright room, white and soft blue.
```

### Theme: lava

- File: `src/app/qml/interfaces/inicio/Creadores/lava.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the cover (estudio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: dark red and orange light.
```

### Card: streaming-juegos

- File: `src/app/qml/interfaces/inicio/Creadores/plantilla-streaming-juegos.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (estudio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Playful tactile 3D scene of handmade clay and soft plastic, rounded shapes, studio lighting with glowing colored lights, very detailed materials.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A player with headphones and a controller, excited, lit by the screen.
```

### Card: entrevista

- File: `src/app/qml/interfaces/inicio/Creadores/plantilla-entrevista.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (estudio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Playful tactile 3D scene of handmade clay and soft plastic, rounded shapes, studio lighting with glowing colored lights, very detailed materials.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Two people laugh across a desk with two studio microphones.
```

### Card: charla-chat

- File: `src/app/qml/interfaces/inicio/Creadores/plantilla-charla-chat.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (estudio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Playful tactile 3D scene of handmade clay and soft plastic, rounded shapes, studio lighting with glowing colored lights, very detailed materials.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A host waves at the camera while blank speech bubbles float around.
```

### Card: blanco

- File: `src/app/qml/interfaces/inicio/Creadores/plantilla-blanco.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (estudio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Playful tactile 3D scene of handmade clay and soft plastic, rounded shapes, studio lighting with glowing colored lights, very detailed materials.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty desk with a microphone, headphones and a lamp.
```
