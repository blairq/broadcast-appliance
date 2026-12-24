**English** · [Español](IMAGE-PROMPTS.es.md)

# Image prompts

The illustrations of OurMatch were made with an image model. These are the prompts, complete, to repeat them or to make others in the same style. All the people are invented.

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

## OurMatch

### Cover: cancha

- File: `src/app/qml/interfaces/inicio/Deportes/cancha.jpg`
- Model: `gemini-3-pro-image`. Size: 21:9, 2K. Reference: none.

```text
Cinematic sports photography: long lens, frozen peak action with a hint of motion blur, dust and sweat, natural light, shallow depth of field.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Very wide 21:9 composition. The left 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the right half and nothing important touches the edges.

Scene: A neighborhood football match at the decisive moment: a player strikes the ball towards the goal and the goalkeeper stretches, with a small stand of families behind. Plain shirts without crests.

Palette and light: green pitch, sunny afternoon.
```

### Retouch of the cover: cancha

- File: `src/app/qml/interfaces/inicio/Deportes/cancha.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the first version of the cover.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. Cinematic sports photograph. The left 45 percent is an out-of-focus deep green pitch and trees in shade, dark enough for white text. The striker wears a plain bright yellow shirt and the goalkeeper plain blue, both heads complete with space above, on a vivid green grass pitch in warm afternoon sun, small stand of families behind, in the right half.
```

### Theme: ladrillo

- File: `src/app/qml/interfaces/inicio/Deportes/ladrillo.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the cover (cancha).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: the same moment as a tennis point on an orange clay court.
```

### Theme: azul

- File: `src/app/qml/interfaces/inicio/Deportes/azul.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the cover (cancha).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: the same moment as a hockey match on a blue court.
```

### Theme: estadio

- File: `src/app/qml/interfaces/inicio/Deportes/estadio.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the cover (cancha).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: night match, floodlights and mist.
```

### Card: deportivo

- File: `src/app/qml/interfaces/inicio/Deportes/plantilla-deportivo.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (cancha).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Cinematic sports photography: long lens, frozen peak action with a hint of motion blur, dust and sweat, natural light, shallow depth of field.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Two players from different teams fight for the ball, close up.
```

### Card: torneo

- File: `src/app/qml/interfaces/inicio/Deportes/plantilla-torneo.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (cancha).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Cinematic sports photography: long lens, frozen peak action with a hint of motion blur, dust and sweat, natural light, shallow depth of field.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A team lifts a cup and celebrates.
```

### Card: blanco

- File: `src/app/qml/interfaces/inicio/Deportes/plantilla-blanco.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (cancha).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Cinematic sports photography: long lens, frozen peak action with a hint of motion blur, dust and sweat, natural light, shallow depth of field.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A ball alone on the center spot of an empty pitch at sunrise.
```
