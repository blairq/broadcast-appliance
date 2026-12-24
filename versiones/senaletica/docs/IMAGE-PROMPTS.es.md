[English](IMAGE-PROMPTS.md) · **Español**

# Los prompts de las imágenes

Las ilustraciones de OurSigns se hicieron con un modelo de imágenes. Estos son los prompts, completos, para repetirlas o hacer otras del mismo estilo. Van en inglés, como se mandaron. Todas las personas son inventadas.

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
