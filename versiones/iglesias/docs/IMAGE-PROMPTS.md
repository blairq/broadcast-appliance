**English** · [Español](IMAGE-PROMPTS.es.md)

# Image prompts

The illustrations of OurWorship were made with an image model. These are the prompts, complete, to repeat them or to make others in the same style. All the people are invented.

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

## OurWorship

### Cover: vitral

- File: `src/app/qml/interfaces/inicio/Iglesias/vitral.jpg`
- Model: `gemini-3-pro-image`. Size: 9:16, 2K. Reference: none.

```text
Classical oil painting with rich glazes and quiet candlelit chiaroscuro, in the spirit of a museum canvas but with present-day people.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Tall 9:16 composition. The top 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the lower half and nothing important touches the edges.

Scene: The inside of a small community church during a service: a few people seen from behind sing together, light from a tall stained glass window falls on the wooden pews and on a simple altar with candles.

Palette and light: burgundy shadows and colored light from the glass.
```

### Retouch of the cover: vitral

- File: `src/app/qml/interfaces/inicio/Iglesias/vitral.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the first version of the cover.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. The empty top 45 percent becomes the dark wooden vault of the same church, burgundy shadows, continuous with the walls, with the stained glass light fading into it.
```

### Theme: adviento

- File: `src/app/qml/interfaces/inicio/Iglesias/adviento.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the cover (vitral).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: deep violet, candlelight.
```

### Theme: piedra

- File: `src/app/qml/interfaces/inicio/Iglesias/piedra.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the cover (vitral).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: warm grey stone, soft daylight.
```

### Theme: vigilia

- File: `src/app/qml/interfaces/inicio/Iglesias/vigilia.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the cover (vitral).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: night, almost dark, many small candles.
```

### Card: misa

- File: `src/app/qml/interfaces/inicio/Iglesias/plantilla-misa.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (vitral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Classical oil painting with rich glazes and quiet candlelit chiaroscuro, in the spirit of a museum canvas but with present-day people.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A priest with open arms at an altar with bread and a chalice.
```

### Card: culto

- File: `src/app/qml/interfaces/inicio/Iglesias/plantilla-culto.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (vitral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Classical oil painting with rich glazes and quiet candlelit chiaroscuro, in the spirit of a museum canvas but with present-day people.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A small worship band, a singer with eyes closed and raised hands in the audience.
```

### Card: casamiento

- File: `src/app/qml/interfaces/inicio/Iglesias/plantilla-casamiento.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (vitral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Classical oil painting with rich glazes and quiet candlelit chiaroscuro, in the spirit of a museum canvas but with present-day people.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A couple holding hands before the altar, seen close, flowers.
```

### Card: ceremonia

- File: `src/app/qml/interfaces/inicio/Iglesias/plantilla-ceremonia.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (vitral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Classical oil painting with rich glazes and quiet candlelit chiaroscuro, in the spirit of a museum canvas but with present-day people.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A baptism: a baby in white held over a simple stone font.
```

### Card: blanco

- File: `src/app/qml/interfaces/inicio/Iglesias/plantilla-blanco.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (vitral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Classical oil painting with rich glazes and quiet candlelit chiaroscuro, in the spirit of a museum canvas but with present-day people.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: One lit candle on an empty altar.
```
