[English](IMAGE-PROMPTS.md) · **Español**

# Los prompts de las imágenes

Las ilustraciones de OurMeet se hicieron con un modelo de imágenes. Estos son los prompts, completos, para repetirlas o hacer otras del mismo estilo. Van en inglés, como se mandaron. Todas las personas son inventadas.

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
