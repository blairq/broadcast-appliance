**English** · [Español](IMAGE-PROMPTS.es.md)

# Image prompts

The illustrations of OurAssembly were made with an image model. These are the prompts, complete, to repeat them or to make others in the same style. All the people are invented.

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

## OurAssembly

### Cover: voto

- File: `src/app/qml/interfaces/inicio/Asambleas/voto.jpg`
- Model: `gemini-3-pro-image`. Size: 21:9, 2K. Reference: none.

```text
Hand-carved linocut print in a few solid inks, with visible gouge marks and paper texture, strong and warm, in the tradition of community print workshops.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Very wide 21:9 composition. The left 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the right half and nothing important touches the edges.

Scene: Neighbors of all ages in a club hall raise their hands to vote, seen from the side of the room, with a small table and two people counting at the front.

Palette and light: strong red wall, clear light.
```

### Retouch of the cover: voto

- File: `src/app/qml/interfaces/inicio/Asambleas/voto.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the first version of the cover.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. The left 45 percent becomes the plain red wall of the same hall, continuous behind the people, with only faint carving texture. Linocut print, ink to the very edge.
```

### Theme: barrio

- File: `src/app/qml/interfaces/inicio/Asambleas/barrio.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the cover (voto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: terracotta and green, afternoon.
```

### Theme: cooperativa

- File: `src/app/qml/interfaces/inicio/Asambleas/cooperativa.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the cover (voto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: deep green and wheat tones.
```

### Theme: noche

- File: `src/app/qml/interfaces/inicio/Asambleas/noche.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the cover (voto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: evening, navy blue, warm lamps.
```

### Card: asamblea-votacion

- File: `src/app/qml/interfaces/inicio/Asambleas/plantilla-asamblea-votacion.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (voto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Hand-carved linocut print in a few solid inks, with visible gouge marks and paper texture, strong and warm, in the tradition of community print workshops.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Raised hands and a ballot box in the center.
```

### Card: asamblea-remota

- File: `src/app/qml/interfaces/inicio/Asambleas/plantilla-asamblea-remota.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (voto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Hand-carved linocut print in a few solid inks, with visible gouge marks and paper texture, strong and warm, in the tradition of community print workshops.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A woman at her kitchen table raises her hand in front of a laptop that shows the assembly.
```

### Card: consorcio

- File: `src/app/qml/interfaces/inicio/Asambleas/plantilla-consorcio.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (voto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Hand-carved linocut print in a few solid inks, with visible gouge marks and paper texture, strong and warm, in the tradition of community print workshops.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Neighbors talk in the lobby of an apartment building around a table with papers.
```

### Card: blanco

- File: `src/app/qml/interfaces/inicio/Asambleas/plantilla-blanco.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (voto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Hand-carved linocut print in a few solid inks, with visible gouge marks and paper texture, strong and warm, in the tradition of community print workshops.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty hall with rows of chairs and a small table.
```
