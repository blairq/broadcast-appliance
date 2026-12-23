**English** · [Español](IMAGE-PROMPTS.es.md)

# Image prompts

The illustrations of OurCouncil were made with an image model. These are the prompts, complete, to repeat them or to make others in the same style. All the people are invented.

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

## OurCouncil

### Cover: recinto

- File: `src/app/qml/interfaces/inicio/Gobierno/recinto.jpg`
- Model: `gemini-3-pro-image`. Size: 21:9, 2K. Reference: none.

```text
Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Very wide 21:9 composition. The left 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the right half and nothing important touches the edges.

Scene: A small council chamber with curved wooden benches: members sit at their seats with microphones, one stands to speak, tall windows and columns behind.

Palette and light: deep blue carpet and dark wood.
```

### Theme: bandera

- File: `src/app/qml/interfaces/inicio/Gobierno/bandera.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the cover (recinto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: pale sky blue and white with a warm light.
```

### Theme: marmol

- File: `src/app/qml/interfaces/inicio/Gobierno/marmol.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the cover (recinto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: white marble and grey, daylight.
```

### Theme: nocturna

- File: `src/app/qml/interfaces/inicio/Gobierno/nocturna.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the cover (recinto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: evening session, dark blue, warm bench lamps.
```

### Card: sesion-deliberativa

- File: `src/app/qml/interfaces/inicio/Gobierno/plantilla-sesion-deliberativa.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (recinto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Members at curved benches, one stands and speaks at a microphone.
```

### Card: comision

- File: `src/app/qml/interfaces/inicio/Gobierno/plantilla-comision.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (recinto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Five people around a table with stacks of files.
```

### Card: audiencia-publica

- File: `src/app/qml/interfaces/inicio/Gobierno/plantilla-audiencia-publica.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (recinto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A neighbor speaks at a lectern in front of officials and the public.
```

### Card: acto

- File: `src/app/qml/interfaces/inicio/Gobierno/plantilla-acto.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (recinto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An official speaks from a podium outdoors on the steps of a building with columns, a crowd listens.
```

### Card: blanco

- File: `src/app/qml/interfaces/inicio/Gobierno/plantilla-blanco.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (recinto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty council chamber with a gavel in front.
```
