**English** · [Español](IMAGE-PROMPTS.es.md)

# Image prompts

The illustrations of the ten systems were made with an image model. These are the prompts, complete, to repeat them or to make others in the same style. All the people are invented.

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
