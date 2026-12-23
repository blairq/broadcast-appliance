**English** · [Español](IMAGE-PROMPTS.es.md)

# Image prompts

The illustrations of OurCeremony were made with an image model. These are the prompts, complete, to repeat them or to make others in the same style. All the people are invented.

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

## OurCeremony

### Cover: patio

- File: `src/app/qml/interfaces/inicio/Actos/patio.jpg`
- Model: `gemini-3-pro-image`. Size: 9:16, 2K. Reference: none.

```text
Delicate watercolor with fine loose ink lines on textured paper, luminous and tender, like a beautiful illustrated book.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Tall 9:16 composition. The top 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the lower half and nothing important touches the edges.

Scene: A school graduation in a courtyard: a young graduate walks across a small stage to receive a diploma from a teacher, families seen from behind applaud, plain colored bunting hangs above.

Palette and light: clear sky blue day.
```

### Retouch of the cover: patio

- File: `src/app/qml/interfaces/inicio/Actos/patio.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the first version of the cover.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. The empty top 45 percent becomes a deep blue sky painted in watercolor that grows gradually lighter down to the treetops, dark enough for white text.
```

### Theme: otono

- File: `src/app/qml/interfaces/inicio/Actos/otono.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the cover (patio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: autumn afternoon, rust and gold leaves.
```

### Theme: primavera

- File: `src/app/qml/interfaces/inicio/Actos/primavera.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the cover (patio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: fresh green and pink blossom.
```

### Theme: gala

- File: `src/app/qml/interfaces/inicio/Actos/gala.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the cover (patio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: evening, dark navy, warm stage lights.
```

### Card: acto

- File: `src/app/qml/interfaces/inicio/Actos/plantilla-acto.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (patio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Delicate watercolor with fine loose ink lines on textured paper, luminous and tender, like a beautiful illustrated book.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Children in white school smocks sing together under plain sky blue and white bunting.
```

### Card: colacion

- File: `src/app/qml/interfaces/inicio/Actos/plantilla-colacion.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (patio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Delicate watercolor with fine loose ink lines on textured paper, luminous and tender, like a beautiful illustrated book.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A smiling graduate in cap and gown holds a rolled diploma, family behind.
```

### Card: blanco

- File: `src/app/qml/interfaces/inicio/Actos/plantilla-blanco.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (patio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Delicate watercolor with fine loose ink lines on textured paper, luminous and tender, like a beautiful illustrated book.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty small stage with a microphone and a curtain.
```
