**English** · [Español](IMAGE-PROMPTS.es.md)

# Image prompts

The illustrations of OurSigns were made with an image model. These are the prompts, complete, to repeat them or to make others in the same style. All the people are invented.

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

## OurSigns

### Cover: aeropuerto

- File: `src/app/qml/interfaces/inicio/Senaletica/aeropuerto.jpg`
- Model: `gemini-3-pro-image`. Size: 21:9, 2K. Reference: none.

```text
Mid-century lithograph travel poster: confident simplified shapes modeled with soft airbrushed gradients and grain, elegant and sunny.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Very wide 21:9 composition. The left 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the right half and nothing important touches the edges.

Scene: The entrance of a lively cultural center café: people pass by and a person behind the counter smiles, under two wall screens that show only abstract color shapes.

Palette and light: black and signal yellow, modern hall.
```

### Retouch of the cover: aeropuerto

- File: `src/app/qml/interfaces/inicio/Senaletica/aeropuerto.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the first version of the cover.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. The left 45 percent becomes the plain, very dark, almost black wall of the same hall, with the warm yellow light reaching it gradually.
```

### Theme: clinica

- File: `src/app/qml/interfaces/inicio/Senaletica/clinica.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the cover (aeropuerto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: calm white and aqua waiting room.
```

### Theme: cafe

- File: `src/app/qml/interfaces/inicio/Senaletica/cafe.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the cover (aeropuerto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: coffee brown and cream, warm lamps.
```

### Theme: pantalla

- File: `src/app/qml/interfaces/inicio/Senaletica/pantalla.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 2K. Reference: the cover (aeropuerto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: dark blue evening, glow of the screens.
```

### Card: senaletica

- File: `src/app/qml/interfaces/inicio/Senaletica/plantilla-senaletica.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (aeropuerto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Mid-century lithograph travel poster: confident simplified shapes modeled with soft airbrushed gradients and grain, elegant and sunny.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A bright hall with three wall screens showing abstract shapes and people walking by.
```

### Card: menu

- File: `src/app/qml/interfaces/inicio/Senaletica/plantilla-menu.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (aeropuerto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Mid-century lithograph travel poster: confident simplified shapes modeled with soft airbrushed gradients and grain, elegant and sunny.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A counter with coffee, pastries and fruit under a glowing menu screen with only abstract color blocks.
```

### Card: sala-espera

- File: `src/app/qml/interfaces/inicio/Senaletica/plantilla-sala-espera.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (aeropuerto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Mid-century lithograph travel poster: confident simplified shapes modeled with soft airbrushed gradients and grain, elegant and sunny.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Three people wait seated in a calm room with a plant and a wall screen.
```

### Card: blanco

- File: `src/app/qml/interfaces/inicio/Senaletica/plantilla-blanco.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (aeropuerto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Mid-century lithograph travel poster: confident simplified shapes modeled with soft airbrushed gradients and grain, elegant and sunny.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: One blank glowing screen on an empty wall.
```
