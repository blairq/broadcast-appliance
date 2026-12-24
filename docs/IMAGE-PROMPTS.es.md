[English](IMAGE-PROMPTS.md) · **Español**

# Los prompts de las imágenes

Las ilustraciones de los diez sistemas se hicieron con un modelo de imágenes. Estos son los prompts, completos, para repetirlas o hacer otras del mismo estilo. Van en inglés, como se mandaron. Todas las personas son inventadas.

Lo escribe `tools/generar/imagenes.py` de Broadcast Appliance con `assets/imagenes/pedidos.json`: no se edita acá.

## Cómo se hicieron

1. **Portada.** El primer tema, solo con texto, con `gemini-3-pro-image` a 2K.
2. **Retoque**, donde lo hay: la portada otra vez, con ella misma de referencia, con `gemini-nano-banana-2.1`. La retocada es la que está en el programa.
3. **Temas y tarjetas de las plantillas.** Con `gemini-nano-banana-2.1` y la portada terminada de referencia, para que combinen.

El mismo prompt nunca da dos veces la misma imagen.

Imágenes sin prompt propio:

- La de carga (`carga.jpg`) es un recorte de la portada.
- Las cámaras de las capturas son recortes de las portadas y las tarjetas, salvo las de «Imagen de demostración».
- Los modelos son los que el script usa si no se le dice otro. No se guardó un registro de cada pedido.

## OurCeremony

### Portada: patio

- Archivo: `src/app/qml/interfaces/inicio/Actos/patio.jpg`
- Modelo: `gemini-3-pro-image`. Tamaño: 9:16, 2K. Referencia: ninguna.

```text
Delicate watercolor with fine loose ink lines on textured paper, luminous and tender, like a beautiful illustrated book.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Tall 9:16 composition. The top 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the lower half and nothing important touches the edges.

Scene: A school graduation in a courtyard: a young graduate walks across a small stage to receive a diploma from a teacher, families seen from behind applaud, plain colored bunting hangs above.

Palette and light: clear sky blue day.
```

### Retoque de la portada: patio

- Archivo: `src/app/qml/interfaces/inicio/Actos/patio.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la primera versión de la portada.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. The empty top 45 percent becomes a deep blue sky painted in watercolor that grows gradually lighter down to the treetops, dark enough for white text.
```

### Tema: otono

- Archivo: `src/app/qml/interfaces/inicio/Actos/otono.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (patio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: autumn afternoon, rust and gold leaves.
```

### Tema: primavera

- Archivo: `src/app/qml/interfaces/inicio/Actos/primavera.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (patio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: fresh green and pink blossom.
```

### Tema: gala

- Archivo: `src/app/qml/interfaces/inicio/Actos/gala.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (patio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: evening, dark navy, warm stage lights.
```

### Tarjeta: acto

- Archivo: `src/app/qml/interfaces/inicio/Actos/plantilla-acto.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (patio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Delicate watercolor with fine loose ink lines on textured paper, luminous and tender, like a beautiful illustrated book.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Children in white school smocks sing together under plain sky blue and white bunting.
```

### Tarjeta: colacion

- Archivo: `src/app/qml/interfaces/inicio/Actos/plantilla-colacion.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (patio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Delicate watercolor with fine loose ink lines on textured paper, luminous and tender, like a beautiful illustrated book.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A smiling graduate in cap and gown holds a rolled diploma, family behind.
```

### Tarjeta: blanco

- Archivo: `src/app/qml/interfaces/inicio/Actos/plantilla-blanco.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (patio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Delicate watercolor with fine loose ink lines on textured paper, luminous and tender, like a beautiful illustrated book.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty small stage with a microphone and a curtain.
```

## OurAssembly

### Portada: voto

- Archivo: `src/app/qml/interfaces/inicio/Asambleas/voto.jpg`
- Modelo: `gemini-3-pro-image`. Tamaño: 21:9, 2K. Referencia: ninguna.

```text
Hand-carved linocut print in a few solid inks, with visible gouge marks and paper texture, strong and warm, in the tradition of community print workshops.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Very wide 21:9 composition. The left 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the right half and nothing important touches the edges.

Scene: Neighbors of all ages in a club hall raise their hands to vote, seen from the side of the room, with a small table and two people counting at the front.

Palette and light: strong red wall, clear light.
```

### Retoque de la portada: voto

- Archivo: `src/app/qml/interfaces/inicio/Asambleas/voto.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la primera versión de la portada.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. The left 45 percent becomes the plain red wall of the same hall, continuous behind the people, with only faint carving texture. Linocut print, ink to the very edge.
```

### Tema: barrio

- Archivo: `src/app/qml/interfaces/inicio/Asambleas/barrio.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (voto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: terracotta and green, afternoon.
```

### Tema: cooperativa

- Archivo: `src/app/qml/interfaces/inicio/Asambleas/cooperativa.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (voto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: deep green and wheat tones.
```

### Tema: noche

- Archivo: `src/app/qml/interfaces/inicio/Asambleas/noche.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (voto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: evening, navy blue, warm lamps.
```

### Tarjeta: asamblea-votacion

- Archivo: `src/app/qml/interfaces/inicio/Asambleas/plantilla-asamblea-votacion.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (voto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Hand-carved linocut print in a few solid inks, with visible gouge marks and paper texture, strong and warm, in the tradition of community print workshops.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Raised hands and a ballot box in the center.
```

### Tarjeta: asamblea-remota

- Archivo: `src/app/qml/interfaces/inicio/Asambleas/plantilla-asamblea-remota.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (voto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Hand-carved linocut print in a few solid inks, with visible gouge marks and paper texture, strong and warm, in the tradition of community print workshops.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A woman at her kitchen table raises her hand in front of a laptop that shows the assembly.
```

### Tarjeta: consorcio

- Archivo: `src/app/qml/interfaces/inicio/Asambleas/plantilla-consorcio.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (voto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Hand-carved linocut print in a few solid inks, with visible gouge marks and paper texture, strong and warm, in the tradition of community print workshops.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Neighbors talk in the lobby of an apartment building around a table with papers.
```

### Tarjeta: blanco

- Archivo: `src/app/qml/interfaces/inicio/Asambleas/plantilla-blanco.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (voto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Hand-carved linocut print in a few solid inks, with visible gouge marks and paper texture, strong and warm, in the tradition of community print workshops.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty hall with rows of chairs and a small table.
```

## OurSummit

### Portada: escenario

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/escenario.jpg`
- Modelo: `gemini-3-pro-image`. Tamaño: 9:16, 2K. Referencia: ninguna.

```text
Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Tall 9:16 composition. The top 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the lower half and nothing important touches the edges.

Scene: A speaker on a stage under a clean beam of light talks to a full audience seen from behind, in front of a large screen with soft abstract shapes.

Palette and light: deep teal with a pink accent.
```

### Retoque de la portada: escenario

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/escenario.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la primera versión de la portada.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. The empty top 45 percent becomes the dark upper space of the same theatre, deep teal, with the beam of light fading into it gradually.
```

### Tema: auditorio

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/auditorio.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (escenario).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: dark wood and warm light.
```

### Tema: neon

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/neon.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (escenario).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: almost black with magenta and cyan glow.
```

### Tema: papel

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/papel.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (escenario).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: light cream hall with ink blue shadows.
```

### Tarjeta: conferencia

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/plantilla-conferencia.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (escenario).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A speaker with a hand microphone in front of a full audience.
```

### Tarjeta: panel

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/plantilla-panel.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (escenario).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Four people in armchairs on a stage in conversation.
```

### Tarjeta: webinar

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/plantilla-webinar.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (escenario).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A speaker on a laptop screen, headphones and a cup beside it.
```

### Tarjeta: lanzamiento

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/plantilla-lanzamiento.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (escenario).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A product under a cloth is revealed on a pedestal while photographers' flashes go off.
```

### Tarjeta: blanco

- Archivo: `src/app/qml/interfaces/inicio/Conferencias/plantilla-blanco.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (escenario).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Limited-palette screen print poster with visible grain, bold light and shadow shapes and slightly misregistered inks, cinematic framing.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty stage with a single beam of light on a stool.
```

## OurShow

### Portada: estudio

- Archivo: `src/app/qml/interfaces/inicio/Creadores/estudio.jpg`
- Modelo: `gemini-3-pro-image`. Tamaño: 21:9, 2K. Referencia: ninguna.

```text
Playful tactile 3D scene of handmade clay and soft plastic, rounded shapes, studio lighting with glowing colored lights, very detailed materials.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Very wide 21:9 composition. The left 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the right half and nothing important touches the edges.

Scene: A young host laughs into a studio microphone at a desk with a monitor, headphones and a small plant, while a guest sits across the desk.

Palette and light: charcoal room with a pink light.
```

### Retoque de la portada: estudio

- Archivo: `src/app/qml/interfaces/inicio/Creadores/estudio.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la primera versión de la portada.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. The left 45 percent becomes the dark charcoal wall of the same studio, softly lit in pink from the right, out of focus. Show both heads complete, with space above the hair, in the right half.
```

### Tema: arcade

- Archivo: `src/app/qml/interfaces/inicio/Creadores/arcade.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (estudio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: violet and turquoise glow.
```

### Tema: claro

- Archivo: `src/app/qml/interfaces/inicio/Creadores/claro.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (estudio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: bright room, white and soft blue.
```

### Tema: lava

- Archivo: `src/app/qml/interfaces/inicio/Creadores/lava.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (estudio).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: dark red and orange light.
```

### Tarjeta: streaming-juegos

- Archivo: `src/app/qml/interfaces/inicio/Creadores/plantilla-streaming-juegos.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (estudio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Playful tactile 3D scene of handmade clay and soft plastic, rounded shapes, studio lighting with glowing colored lights, very detailed materials.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A player with headphones and a controller, excited, lit by the screen.
```

### Tarjeta: entrevista

- Archivo: `src/app/qml/interfaces/inicio/Creadores/plantilla-entrevista.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (estudio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Playful tactile 3D scene of handmade clay and soft plastic, rounded shapes, studio lighting with glowing colored lights, very detailed materials.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Two people laugh across a desk with two studio microphones.
```

### Tarjeta: charla-chat

- Archivo: `src/app/qml/interfaces/inicio/Creadores/plantilla-charla-chat.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (estudio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Playful tactile 3D scene of handmade clay and soft plastic, rounded shapes, studio lighting with glowing colored lights, very detailed materials.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A host waves at the camera while blank speech bubbles float around.
```

### Tarjeta: blanco

- Archivo: `src/app/qml/interfaces/inicio/Creadores/plantilla-blanco.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (estudio).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Playful tactile 3D scene of handmade clay and soft plastic, rounded shapes, studio lighting with glowing colored lights, very detailed materials.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty desk with a microphone, headphones and a lamp.
```

## OurMatch

### Portada: cancha

- Archivo: `src/app/qml/interfaces/inicio/Deportes/cancha.jpg`
- Modelo: `gemini-3-pro-image`. Tamaño: 21:9, 2K. Referencia: ninguna.

```text
Cinematic sports photography: long lens, frozen peak action with a hint of motion blur, dust and sweat, natural light, shallow depth of field.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Very wide 21:9 composition. The left 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the right half and nothing important touches the edges.

Scene: A neighborhood football match at the decisive moment: a player strikes the ball towards the goal and the goalkeeper stretches, with a small stand of families behind. Plain shirts without crests.

Palette and light: green pitch, sunny afternoon.
```

### Retoque de la portada: cancha

- Archivo: `src/app/qml/interfaces/inicio/Deportes/cancha.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la primera versión de la portada.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. Cinematic sports photograph. The left 45 percent is an out-of-focus deep green pitch and trees in shade, dark enough for white text. The striker wears a plain bright yellow shirt and the goalkeeper plain blue, both heads complete with space above, on a vivid green grass pitch in warm afternoon sun, small stand of families behind, in the right half.
```

### Tema: ladrillo

- Archivo: `src/app/qml/interfaces/inicio/Deportes/ladrillo.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (cancha).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: the same moment as a tennis point on an orange clay court.
```

### Tema: azul

- Archivo: `src/app/qml/interfaces/inicio/Deportes/azul.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (cancha).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: the same moment as a hockey match on a blue court.
```

### Tema: estadio

- Archivo: `src/app/qml/interfaces/inicio/Deportes/estadio.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (cancha).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: night match, floodlights and mist.
```

### Tarjeta: deportivo

- Archivo: `src/app/qml/interfaces/inicio/Deportes/plantilla-deportivo.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (cancha).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Cinematic sports photography: long lens, frozen peak action with a hint of motion blur, dust and sweat, natural light, shallow depth of field.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Two players from different teams fight for the ball, close up.
```

### Tarjeta: torneo

- Archivo: `src/app/qml/interfaces/inicio/Deportes/plantilla-torneo.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (cancha).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Cinematic sports photography: long lens, frozen peak action with a hint of motion blur, dust and sweat, natural light, shallow depth of field.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A team lifts a cup and celebrates.
```

### Tarjeta: blanco

- Archivo: `src/app/qml/interfaces/inicio/Deportes/plantilla-blanco.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (cancha).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Cinematic sports photography: long lens, frozen peak action with a hint of motion blur, dust and sweat, natural light, shallow depth of field.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A ball alone on the center spot of an empty pitch at sunrise.
```

## OurCouncil

### Portada: recinto

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/recinto.jpg`
- Modelo: `gemini-3-pro-image`. Tamaño: 21:9, 2K. Referencia: ninguna.

```text
Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Very wide 21:9 composition. The left 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the right half and nothing important touches the edges.

Scene: A small council chamber with curved wooden benches: members sit at their seats with microphones, one stands to speak, tall windows and columns behind.

Palette and light: deep blue carpet and dark wood.
```

### Tema: bandera

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/bandera.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (recinto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: pale sky blue and white with a warm light.
```

### Tema: marmol

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/marmol.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (recinto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: white marble and grey, daylight.
```

### Tema: nocturna

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/nocturna.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (recinto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: evening session, dark blue, warm bench lamps.
```

### Tarjeta: sesion-deliberativa

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/plantilla-sesion-deliberativa.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (recinto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Members at curved benches, one stands and speaks at a microphone.
```

### Tarjeta: comision

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/plantilla-comision.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (recinto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Five people around a table with stacks of files.
```

### Tarjeta: audiencia-publica

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/plantilla-audiencia-publica.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (recinto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A neighbor speaks at a lectern in front of officials and the public.
```

### Tarjeta: acto

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/plantilla-acto.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (recinto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An official speaks from a podium outdoors on the steps of a building with columns, a crowd listens.
```

### Tarjeta: blanco

- Archivo: `src/app/qml/interfaces/inicio/Gobierno/plantilla-blanco.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (recinto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Fine pen-and-ink drawing with engraved cross-hatching and restrained color washes, sober and elegant, like the illustration of a quality newspaper.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty council chamber with a gavel in front.
```

## OurWorship

### Portada: vitral

- Archivo: `src/app/qml/interfaces/inicio/Iglesias/vitral.jpg`
- Modelo: `gemini-3-pro-image`. Tamaño: 9:16, 2K. Referencia: ninguna.

```text
Classical oil painting with rich glazes and quiet candlelit chiaroscuro, in the spirit of a museum canvas but with present-day people.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Tall 9:16 composition. The top 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the lower half and nothing important touches the edges.

Scene: The inside of a small community church during a service: a few people seen from behind sing together, light from a tall stained glass window falls on the wooden pews and on a simple altar with candles.

Palette and light: burgundy shadows and colored light from the glass.
```

### Retoque de la portada: vitral

- Archivo: `src/app/qml/interfaces/inicio/Iglesias/vitral.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la primera versión de la portada.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. The empty top 45 percent becomes the dark wooden vault of the same church, burgundy shadows, continuous with the walls, with the stained glass light fading into it.
```

### Tema: adviento

- Archivo: `src/app/qml/interfaces/inicio/Iglesias/adviento.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (vitral).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: deep violet, candlelight.
```

### Tema: piedra

- Archivo: `src/app/qml/interfaces/inicio/Iglesias/piedra.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (vitral).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: warm grey stone, soft daylight.
```

### Tema: vigilia

- Archivo: `src/app/qml/interfaces/inicio/Iglesias/vigilia.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (vitral).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: night, almost dark, many small candles.
```

### Tarjeta: misa

- Archivo: `src/app/qml/interfaces/inicio/Iglesias/plantilla-misa.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (vitral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Classical oil painting with rich glazes and quiet candlelit chiaroscuro, in the spirit of a museum canvas but with present-day people.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A priest with open arms at an altar with bread and a chalice.
```

### Tarjeta: culto

- Archivo: `src/app/qml/interfaces/inicio/Iglesias/plantilla-culto.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (vitral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Classical oil painting with rich glazes and quiet candlelit chiaroscuro, in the spirit of a museum canvas but with present-day people.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A small worship band, a singer with eyes closed and raised hands in the audience.
```

### Tarjeta: casamiento

- Archivo: `src/app/qml/interfaces/inicio/Iglesias/plantilla-casamiento.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (vitral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Classical oil painting with rich glazes and quiet candlelit chiaroscuro, in the spirit of a museum canvas but with present-day people.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A couple holding hands before the altar, seen close, flowers.
```

### Tarjeta: ceremonia

- Archivo: `src/app/qml/interfaces/inicio/Iglesias/plantilla-ceremonia.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (vitral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Classical oil painting with rich glazes and quiet candlelit chiaroscuro, in the spirit of a museum canvas but with present-day people.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A baptism: a baby in white held over a simple stone font.
```

### Tarjeta: blanco

- Archivo: `src/app/qml/interfaces/inicio/Iglesias/plantilla-blanco.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (vitral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Classical oil painting with rich glazes and quiet candlelit chiaroscuro, in the spirit of a museum canvas but with present-day people.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: One lit candle on an empty altar.
```

## OurClass

La primera imagen (recreo) se hizo minutos antes de separar el estilo de cada sistema en su propio campo. El prompt de abajo es el que está hoy en los datos: el texto que se mandó pudo ser apenas distinto, y esa versión anterior no se guardó.

### Portada: recreo

- Archivo: `src/app/qml/interfaces/inicio/Maestros/recreo.jpg`
- Modelo: `gemini-3-pro-image`. Tamaño: 9:16, 2K. Referencia: ninguna.

```text
Editorial illustration painted in gouache, with visible brush texture and soft directional light, like the cover of a well-made magazine.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Tall 9:16 composition. The top 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the lower half and nothing important touches the edges.

Scene: A teacher in a bright classroom, seen from the side, explains something with an open gesture next to a laptop. Two students at their desks listen, and on the laptop screen three more students follow from home. A window lets in morning light.

Palette and light: morning light, deep blue wall, small touches of warm yellow.
```

### Tema: pizarron

- Archivo: `src/app/qml/interfaces/inicio/Maestros/pizarron.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (recreo).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: deep green chalkboard wall, chalk dust in the light, touches of yellow.
```

### Tema: cuaderno

- Archivo: `src/app/qml/interfaces/inicio/Maestros/cuaderno.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (recreo).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: warm cream paper tones with brick red wall and blue details.
```

### Tema: noche

- Archivo: `src/app/qml/interfaces/inicio/Maestros/noche.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (recreo).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: evening class, navy blue wall, a warm desk lamp.
```

### Tarjeta: clase-hibrida

- Archivo: `src/app/qml/interfaces/inicio/Maestros/plantilla-clase-hibrida.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (recreo).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Editorial illustration painted in gouache, with visible brush texture and soft directional light, like the cover of a well-made magazine.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A teacher seen from behind the students points at a board, with a laptop on the desk showing students at home.
```

### Tarjeta: clase-grabada

- Archivo: `src/app/qml/interfaces/inicio/Maestros/plantilla-clase-grabada.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (recreo).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Editorial illustration painted in gouache, with visible brush texture and soft directional light, like the cover of a well-made magazine.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A teacher alone at a desk speaks to a camera on a small tripod, friendly.
```

### Tarjeta: taller

- Archivo: `src/app/qml/interfaces/inicio/Maestros/plantilla-taller.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (recreo).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Editorial illustration painted in gouache, with visible brush texture and soft directional light, like the cover of a well-made magazine.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Four students around one table work on something with their hands and talk.
```

### Tarjeta: webinar

- Archivo: `src/app/qml/interfaces/inicio/Maestros/plantilla-webinar.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (recreo).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Editorial illustration painted in gouache, with visible brush texture and soft directional light, like the cover of a well-made magazine.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A laptop screen filled with nine smiling people of different ages, a hand taking notes beside it.
```

### Tarjeta: blanco

- Archivo: `src/app/qml/interfaces/inicio/Maestros/plantilla-blanco.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (recreo).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Editorial illustration painted in gouache, with visible brush texture and soft directional light, like the cover of a well-made magazine.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty desk with a closed notebook, a pencil and an apple, in window light.
```

### Imagen de demostración: personas

- Archivo: solo en las capturas
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 16:9, 2K. Referencia: la portada (recreo).
- Se usó para: cuatro imágenes de cámara, una por rectángulo.

```text
Same gouache painting style as the reference image, but a new picture: an exact 2 by 2 grid of four equal rectangles that touch each other, with no gaps, borders or gutters. Each rectangle is a webcam view of a different ordinary fully clothed school student of about sixteen sitting at a desk at home, head and shoulders centred, looking at the camera with a friendly attentive face, warm lamp or window light, simple home background. Top left: boy with short brown hair, teal sweater. Top right: girl with dark curly hair, orange sweater. Bottom left: girl with long dark hair and glasses, plum shirt. Bottom right: boy with short black hair and glasses, blue shirt. No text, no interface, no logos.
```

### Imagen de demostración: celula

- Archivo: solo en las capturas
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 16:9, 1K. Referencia: la portada (recreo).
- Se usó para: la lámina de la clase; los rótulos se agregaron después.

```text
Same gouache painting style as the reference image, but a new picture: a school science slide illustration of one animal cell in cross-section, scientifically plausible, seen from the front, large oval centred, with a big violet nucleus and nucleolus in the centre, rough endoplasmic reticulum around it, orange mitochondria, green Golgi apparatus, lysosomes and a pale vacuole. Plain warm cream paper background with wide empty margins on the left and right and at the top. No text, no labels, no lines, no people.
```

## OurMeet

### Portada: coral

- Archivo: `src/app/qml/interfaces/inicio/Reuniones/coral.jpg`
- Modelo: `gemini-3-pro-image`. Tamaño: 9:16, 2K. Referencia: ninguna.

```text
Handmade layered cut-paper scene photographed in a studio: thick textured papers, crisp edges, real soft shadows between layers.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Tall 9:16 composition. The top 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the lower half and nothing important touches the edges.

Scene: Four coworkers of different ages talk around a wooden table with notebooks and coffee, and a screen at the end of the table shows two colleagues who join from home.

Palette and light: coral wall, friendly daylight.
```

### Retoque de la portada: coral

- Archivo: `src/app/qml/interfaces/inicio/Reuniones/coral.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la primera versión de la portada.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. Give every person, also those on the screen, a friendly face with simple eyes, nose and mouth made of small cut papers. The wall has the same even deep coral color, darker toward the top.
```

### Tema: bosque

- Archivo: `src/app/qml/interfaces/inicio/Reuniones/bosque.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (coral).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: deep forest green, plants.
```

### Tema: ciruela

- Archivo: `src/app/qml/interfaces/inicio/Reuniones/ciruela.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (coral).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: plum tones, late afternoon.
```

### Tema: noche

- Archivo: `src/app/qml/interfaces/inicio/Reuniones/noche.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 9:16, 2K. Referencia: la portada (coral).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: night, city lights behind the window.
```

### Tarjeta: reunion-chica

- Archivo: `src/app/qml/interfaces/inicio/Reuniones/plantilla-reunion-chica.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (coral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Handmade layered cut-paper scene photographed in a studio: thick textured papers, crisp edges, real soft shadows between layers.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Three people talk around a small round table.
```

### Tarjeta: reunion-hibrida

- Archivo: `src/app/qml/interfaces/inicio/Reuniones/plantilla-reunion-hibrida.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (coral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Handmade layered cut-paper scene photographed in a studio: thick textured papers, crisp edges, real soft shadows between layers.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Two people at a table look at a wall screen with two more people on it.
```

### Tarjeta: directorio

- Archivo: `src/app/qml/interfaces/inicio/Reuniones/plantilla-directorio.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (coral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Handmade layered cut-paper scene photographed in a studio: thick textured papers, crisp edges, real soft shadows between layers.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Five people at a long table with folders, one stands and speaks.
```

### Tarjeta: presentacion-cliente

- Archivo: `src/app/qml/interfaces/inicio/Reuniones/plantilla-presentacion-cliente.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (coral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Handmade layered cut-paper scene photographed in a studio: thick textured papers, crisp edges, real soft shadows between layers.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A person presents a chart with colored shapes on a screen to a client.
```

### Tarjeta: blanco

- Archivo: `src/app/qml/interfaces/inicio/Reuniones/plantilla-blanco.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (coral).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Handmade layered cut-paper scene photographed in a studio: thick textured papers, crisp edges, real soft shadows between layers.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: An empty table with four chairs and a coffee cup.
```

## OurSigns

### Portada: aeropuerto

- Archivo: `src/app/qml/interfaces/inicio/Senaletica/aeropuerto.jpg`
- Modelo: `gemini-3-pro-image`. Tamaño: 21:9, 2K. Referencia: ninguna.

```text
Mid-century lithograph travel poster: confident simplified shapes modeled with soft airbrushed gradients and grain, elegant and sunny.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Very wide 21:9 composition. The left 45 percent must be calm and quite dark, an almost empty surface in the main color, because white text goes over it. The subject sits in the right half and nothing important touches the edges.

Scene: The entrance of a lively cultural center café: people pass by and a person behind the counter smiles, under two wall screens that show only abstract color shapes.

Palette and light: black and signal yellow, modern hall.
```

### Retoque de la portada: aeropuerto

- Archivo: `src/app/qml/interfaces/inicio/Senaletica/aeropuerto.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la primera versión de la portada.

```text
Repaint the reference image in the same style and with the same people and action, as ONE single continuous scene that fills the whole frame edge to edge: no border, no paper margin, no frame, no panels, no dividing line, no abrupt cut between the empty area and the scene. No text, numbers or logos. The left 45 percent becomes the plain, very dark, almost black wall of the same hall, with the warm yellow light reaching it gradually.
```

### Tema: clinica

- Archivo: `src/app/qml/interfaces/inicio/Senaletica/clinica.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (aeropuerto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: calm white and aqua waiting room.
```

### Tema: cafe

- Archivo: `src/app/qml/interfaces/inicio/Senaletica/cafe.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (aeropuerto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: coffee brown and cream, warm lamps.
```

### Tema: pantalla

- Archivo: `src/app/qml/interfaces/inicio/Senaletica/pantalla.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 2K. Referencia: la portada (aeropuerto).

```text
Keep exactly the same scene, people, composition and painting style as the reference image. Change only the light, the mood and the color palette, as described. The calm dark area for the text stays in the same place.

Palette and light: dark blue evening, glow of the screens.
```

### Tarjeta: senaletica

- Archivo: `src/app/qml/interfaces/inicio/Senaletica/plantilla-senaletica.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (aeropuerto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Mid-century lithograph travel poster: confident simplified shapes modeled with soft airbrushed gradients and grain, elegant and sunny.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A bright hall with three wall screens showing abstract shapes and people walking by.
```

### Tarjeta: menu

- Archivo: `src/app/qml/interfaces/inicio/Senaletica/plantilla-menu.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (aeropuerto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Mid-century lithograph travel poster: confident simplified shapes modeled with soft airbrushed gradients and grain, elegant and sunny.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: A counter with coffee, pastries and fruit under a glowing menu screen with only abstract color blocks.
```

### Tarjeta: sala-espera

- Archivo: `src/app/qml/interfaces/inicio/Senaletica/plantilla-sala-espera.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (aeropuerto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Mid-century lithograph travel poster: confident simplified shapes modeled with soft airbrushed gradients and grain, elegant and sunny.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: Three people wait seated in a calm room with a plant and a wall screen.
```

### Tarjeta: blanco

- Archivo: `src/app/qml/interfaces/inicio/Senaletica/plantilla-blanco.jpg`
- Modelo: `gemini-nano-banana-2.1`. Tamaño: 21:9, 1K. Referencia: la portada (aeropuerto).

```text
A new small picture in exactly the same style, materials, palette and light as the reference image, as if made by the same artist for the same series. Wide 21:9 composition, for a small card: one clear idea, large simple shapes that read well at the size of a thumbnail, faces large enough to recognize, the subject centered and filling the frame. No empty area for text.

Mid-century lithograph travel poster: confident simplified shapes modeled with soft airbrushed gradients and grain, elegant and sunny.

No text, letters, numbers, logos, flags of real countries or watermarks anywhere. Natural proportions, believable hands and faces, everyday clothes. All people are invented. Contemporary and carefully composed, with real depth. Not flat vector art, not clip art.

Scene: One blank glowing screen on an empty wall.
```
