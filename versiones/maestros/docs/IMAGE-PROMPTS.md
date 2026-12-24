**English** · [Español](IMAGE-PROMPTS.es.md)

# Image prompts

The illustrations of OurClass were made with an image model. These are the prompts, complete, to repeat them or to make others in the same style. All the people are invented.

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

## OurClass

The first picture (recreo) was made minutes before the style of each system was split into its own field. The prompt below is the one in the data today: the wording that was sent may have been slightly different, and that earlier version was not saved.

### Cover: recreo

- File: `src/app/qml/interfaces/inicio/Maestros/recreo.jpg`
- Model: `gemini-3-pro-image`. Size: 9:16, 2K. Reference: none.

```text
Editorial illustration painted in gouache, with visible brush texture and soft directional light, like the cover of a well-made magazine.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Tall 9:16 composition. The top 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the lower half and nothing important touches the edges.

Scene: A teacher in a bright classroom, seen from the side, explains something with an open gesture next to a laptop. Two students at their desks listen, and on the laptop screen three more students follow from home. A window lets in morning light.

Palette and light: morning light, deep blue wall, small touches of warm yellow.
```

### Theme: pizarron

- File: `src/app/qml/interfaces/inicio/Maestros/pizarron.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the cover (recreo).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: deep green chalkboard wall, chalk dust in the light, touches of yellow.
```

### Theme: cuaderno

- File: `src/app/qml/interfaces/inicio/Maestros/cuaderno.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the cover (recreo).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: warm cream paper tones with brick red wall and blue details.
```

### Theme: noche

- File: `src/app/qml/interfaces/inicio/Maestros/noche.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 9:16, 2K. Reference: the cover (recreo).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: evening class, navy blue wall, a warm desk lamp.
```

### Card: clase-hibrida

- File: `src/app/qml/interfaces/inicio/Maestros/plantilla-clase-hibrida.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (recreo).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Editorial illustration painted in gouache, with visible brush texture and soft directional light, like the cover of a well-made magazine.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A teacher seen from behind the students points at a board, with a laptop on the desk showing students at home.
```

### Card: clase-grabada

- File: `src/app/qml/interfaces/inicio/Maestros/plantilla-clase-grabada.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (recreo).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Editorial illustration painted in gouache, with visible brush texture and soft directional light, like the cover of a well-made magazine.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A teacher alone at a desk speaks to a camera on a small tripod, friendly.
```

### Card: taller

- File: `src/app/qml/interfaces/inicio/Maestros/plantilla-taller.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (recreo).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Editorial illustration painted in gouache, with visible brush texture and soft directional light, like the cover of a well-made magazine.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Four students around one table work on something with their hands and talk.
```

### Card: webinar

- File: `src/app/qml/interfaces/inicio/Maestros/plantilla-webinar.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (recreo).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Editorial illustration painted in gouache, with visible brush texture and soft directional light, like the cover of a well-made magazine.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A laptop screen filled with nine smiling people of different ages, a hand taking notes beside it.
```

### Card: blanco

- File: `src/app/qml/interfaces/inicio/Maestros/plantilla-blanco.jpg`
- Model: `gemini-nano-banana-2.1`. Size: 21:9, 1K. Reference: the cover (recreo).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Editorial illustration painted in gouache, with visible brush texture and soft directional light, like the cover of a well-made magazine.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty desk with a closed notebook, a pencil and an apple, in window light.
```

### Demo picture: personas

- File: only in the screenshots
- Model: `gemini-nano-banana-2.1`. Size: 16:9, 2K. Reference: the cover (recreo).
- Used for: four webcam pictures, one per rectangle.

```text
Same gouache painting style as the reference image, but a new picture: an exact 2 by 2 grid of four equal rectangles that touch each other, with no gaps, borders or gutters. Each rectangle is a webcam view of a different ordinary fully clothed school student of about sixteen sitting at a desk at home, head and shoulders centred, looking at the camera with a friendly attentive face, warm lamp or window light, simple home background. Top left: boy with short brown hair, teal sweater. Top right: girl with dark curly hair, orange sweater. Bottom left: girl with long dark hair and glasses, plum shirt. Bottom right: boy with short black hair and glasses, blue shirt. No text, no interface, no logos.
```

### Demo picture: celula

- File: only in the screenshots
- Model: `gemini-nano-banana-2.1`. Size: 16:9, 1K. Reference: the cover (recreo).
- Used for: the slide of the class; the labels were added afterwards.

```text
Same gouache painting style as the reference image, but a new picture: a school science slide illustration of one animal cell in cross-section, scientifically plausible, seen from the front, large oval centred, with a big violet nucleus and nucleolus in the centre, rough endoplasmic reticulum around it, orange mitochondria, green Golgi apparatus, lysosomes and a pale vacuole. Plain warm cream paper background with wide empty margins on the left and right and at the top. No text, no labels, no lines, no people.
```
