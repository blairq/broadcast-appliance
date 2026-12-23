**English** · [Español](IMAGE-PROMPTS.es.md)

# Image prompts

The illustrations of OurMeet were made with an image model. These are the prompts, complete, to repeat them or to make others in the same style. All the people are invented.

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

## OurMeet

### Cover: coral

- File: `src/app/qml/interfaces/inicio/Reuniones/coral.jpg`
- Model: `gemini-3-pro-image`. Size: 9:16, 2K. Reference: none.

```text
Handmade layered cut-paper scene photographed in a studio: thick textured papers, crisp edges, real soft shadows between layers.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Tall 9:16 composition. The top 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the lower half and nothing important touches the edges.

Scene: Four coworkers of different ages talk around a wooden table with notebooks and coffee, and a screen at the end of the table shows two colleagues who join from home.

Palette and light: coral wall, friendly daylight.
```

### Retouch of the cover: coral

- File: `src/app/qml/interfaces/inicio/Reuniones/coral.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the first version of the cover.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. Give every person, also those on the screen, a friendly face with simple eyes, nose and mouth made of small cut papers. The wall has the same even deep coral color, darker toward the top.
```

### Theme: bosque

- File: `src/app/qml/interfaces/inicio/Reuniones/bosque.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the cover (coral).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: deep forest green, plants.
```

### Theme: ciruela

- File: `src/app/qml/interfaces/inicio/Reuniones/ciruela.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the cover (coral).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: plum tones, late afternoon.
```

### Theme: noche

- File: `src/app/qml/interfaces/inicio/Reuniones/noche.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the cover (coral).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: night, city lights behind the window.
```

### Card: reunion-chica

- File: `src/app/qml/interfaces/inicio/Reuniones/plantilla-reunion-chica.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (coral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Handmade layered cut-paper scene photographed in a studio: thick textured papers, crisp edges, real soft shadows between layers.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Three people talk around a small round table.
```

### Card: reunion-hibrida

- File: `src/app/qml/interfaces/inicio/Reuniones/plantilla-reunion-hibrida.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (coral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Handmade layered cut-paper scene photographed in a studio: thick textured papers, crisp edges, real soft shadows between layers.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Two people at a table look at a wall screen with two more people on it.
```

### Card: directorio

- File: `src/app/qml/interfaces/inicio/Reuniones/plantilla-directorio.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (coral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Handmade layered cut-paper scene photographed in a studio: thick textured papers, crisp edges, real soft shadows between layers.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Five people at a long table with folders, one stands and speaks.
```

### Card: presentacion-cliente

- File: `src/app/qml/interfaces/inicio/Reuniones/plantilla-presentacion-cliente.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (coral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Handmade layered cut-paper scene photographed in a studio: thick textured papers, crisp edges, real soft shadows between layers.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A person presents a chart with colored shapes on a screen to a client.
```

### Card: blanco

- File: `src/app/qml/interfaces/inicio/Reuniones/plantilla-blanco.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (coral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Handmade layered cut-paper scene photographed in a studio: thick textured papers, crisp edges, real soft shadows between layers.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty table with four chairs and a coffee cup.
```
