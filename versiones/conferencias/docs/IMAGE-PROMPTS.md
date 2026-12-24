**English** · [Español](IMAGE-PROMPTS.es.md)

# Image prompts

The illustrations of OurSummit were made with an image model. These are the prompts, complete, to repeat them or to make others in the same style. All the people are invented.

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

## OurSummit

### Cover: escenario

- File: `src/app/qml/interfaces/inicio/Conferencias/escenario.jpg`
- Model: `gemini-3-pro-image`. Size: 9:16, 2K. Reference: none.

```text
Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Tall 9:16 composition. The top 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the lower half and nothing important touches the edges.

Scene: A speaker on a stage under a clean beam of light talks to a full audience seen from behind, in front of a large screen with soft abstract shapes.

Palette and light: deep teal with a pink accent.
```

### Retouch of the cover: escenario

- File: `src/app/qml/interfaces/inicio/Conferencias/escenario.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the first version of the cover.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. The empty top 45 percent becomes the dark upper space of the same theatre, deep teal, with the beam of light fading into it gradually.
```

### Theme: auditorio

- File: `src/app/qml/interfaces/inicio/Conferencias/auditorio.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the cover (escenario).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: dark wood and warm light.
```

### Theme: neon

- File: `src/app/qml/interfaces/inicio/Conferencias/neon.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the cover (escenario).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: almost black with magenta and cyan glow.
```

### Theme: papel

- File: `src/app/qml/interfaces/inicio/Conferencias/papel.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the cover (escenario).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: light cream hall with ink blue shadows.
```

### Card: conferencia

- File: `src/app/qml/interfaces/inicio/Conferencias/plantilla-conferencia.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (escenario).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A speaker with a hand microphone in front of a full audience.
```

### Card: panel

- File: `src/app/qml/interfaces/inicio/Conferencias/plantilla-panel.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (escenario).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Four people in armchairs on a stage in conversation.
```

### Card: webinar

- File: `src/app/qml/interfaces/inicio/Conferencias/plantilla-webinar.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (escenario).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A speaker on a laptop screen, headphones and a cup beside it.
```

### Card: lanzamiento

- File: `src/app/qml/interfaces/inicio/Conferencias/plantilla-lanzamiento.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (escenario).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A product under a cloth is revealed on a pedestal while photographers' flashes go off.
```

### Card: blanco

- File: `src/app/qml/interfaces/inicio/Conferencias/plantilla-blanco.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (escenario).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty stage with a single beam of light on a stool.
```
