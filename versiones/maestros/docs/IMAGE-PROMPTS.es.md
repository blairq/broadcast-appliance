[English](IMAGE-PROMPTS.md) · **Español**

# Los prompts de las imágenes

Las ilustraciones de OurClass se hicieron con un modelo de imágenes. Estos son los prompts, completos, para repetirlas o hacer otras del mismo estilo. Van en inglés, como se mandaron. Todas las personas son inventadas.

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
