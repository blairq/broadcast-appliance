# El flujo de trabajo y el prompt de cada sistema

Lo escribe `tools/generar/workflows.py` con los datos de cada versión: no se edita acá.

| Qué | Dónde |
|---|---|
| El flujo de trabajo | `versiones/<id>/asistente/<idioma>/workflow.json` |
| El prompt del oficio | `versiones/<id>/asistente/<idioma>/prompt.md` |
| El marco que los une | `assets/idiomas/<idioma>/prompts/sistema.md` |
| El prompt general, igual para todos | `assets/idiomas/<idioma>/prompts/asistente.md` |

El asistente recibe el prompt general y, al final, el marco con el prompt del oficio, el flujo y la lista de módulos
que esa versión no trae (`src/core/programa/PromptPropio.cpp`).

En el flujo, `pantalla` es «Inicio», «Trabajo» o el título de un paso de la ventana del oficio, y `falta` es lo que la
ventana todavía no hace en ese paso: cuando se hace, se borra el campo en los dos idiomas. Los `id` no cambian.

`toca` es lo que la persona toca, con el texto que ve; `comprueba`, cómo sabe que salió bien; y `cuando`, solo en los
imprevistos, lo que se ve cuando pasa. Las etapas son «días antes», «una hora antes», «durante», «imprevistos», «cierre» y
«después». Los pasos `transmision_*` están en todos los sistemas que traen YouTube, adaptados a su oficio.

## OurCeremony: un acto, del protocolo al recuerdo para las familias

Que cada momento salga en su orden y cada nombre esté bien escrito. [El prompt](../../versiones/actos/asistente/es/prompt.md).

- **Organizador:** Arma el protocolo y la lista de nombres. Suele ser la dirección o la secretaría.
- **Locutor:** Conduce el acto y lee los nombres.
- **Operador:** Maneja la música, las cámaras, los nombres en pantalla y la transmisión.

### Antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 1. Elegir el acto | Organizador | Inicio | Elegir acto patrio o aniversario, o colación, o repetir el anterior, y decir fecha, hora y lugar. | Un proyecto con el protocolo en orden. |
| 2. Cargar los nombres | Organizador | Nombres | Pegar la lista de egresados, autoridades y oradores en el orden en que pasan. | La lista completa. |
| 3. Revisar cada nombre | Organizador | Nombres | Que alguien de la institución lea la lista entera, con tildes y apellidos. | Ningún nombre mal escrito al aire. |
| 4. Preparar el himno y la música | Operador | Himno y música | Poner en orden el himno, los ingresos y el cierre, y escuchar cada uno en el salón. | La música correcta, a buen volumen. |
| 5. Preparar el salón | Operador | Pantallas | Elegir qué se ve en cada pantalla. | Los de atrás también ven. |
| 6. Ensayar el orden | Locutor, Operador | El acto | Recorrer todo el protocolo con el locutor, sin salir al aire. | Los dos saben qué viene después. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 7. Empezar el acto | Operador | Trabajo | Salir al aire antes del ingreso y empezar cuando el locutor lo indica. | El ingreso queda en la grabación. |
| 8. Banderas e himno | Operador | Trabajo | Dejar una cámara quieta, sin rótulos, y no cortar hasta que termine. | El momento más formal, sin interrupciones. |
| 9. Mostrar cada nombre | Locutor, Operador | Trabajo | Pasar al siguiente cuando la persona sube. Si alguien falta, saltearlo. | Cada uno con su nombre, en su momento. |

### Después

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 10. Terminar | Operador | Terminar | Dejar la música de cierre y cortar la transmisión y la grabación. | La grabación completa. |
| 11. Compartir con las familias | Organizador | Terminar | Pasar el enlace. Si hay menores, no listado y con permiso de la escuela. | Las familias tienen su recuerdo. |

**Al final queda:** El acto transmitido y grabado, y un enlace para las familias.

**Lo que la ventana todavía no hace:**

- **Cargar los nombres:** La foto de cada egresado junto a su nombre.
- **Mostrar cada nombre:** Botones para saltear a alguien y para volver al anterior.
- **Compartir con las familias:** Las fotos y la lista de egresados en la página.

## OurAssembly: una asamblea, de la convocatoria al acta

Que cada socio, propietario o afiliado sepa qué se decide, pueda votar y confíe en el resultado. [El prompt](../../versiones/asambleas/asistente/es/prompt.md).

- **Secretaría:** Carga el padrón y los puntos, acredita y hace el acta.
- **Quien preside:** Abre la asamblea, da la palabra y proclama los resultados.
- **Operador:** Maneja la pantalla, la grabación y a los que están a distancia. En un consorcio suele ser la misma secretaría.
- **Socio o propietario:** Se acredita, pide la palabra y vota.

### Antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 1. Elegir la asamblea | Secretaría | Inicio | Elegir asamblea con votación, a distancia, o consorcio o club, y decir fecha, hora y lugar. | Un proyecto con las partes de la asamblea. |
| 2. Cargar el padrón | Secretaría | Acreditar | Pegar la planilla con cada persona, si puede votar y cuánto pesa su voto. | El padrón con el que se cuentan el quórum y los votos. |
| 3. Cargar los puntos | Secretaría | Convocar | Escribir cada punto a tratar y la mayoría que pide el estatuto. | El orden del día de la convocatoria. |
| 4. Convocar | Secretaría | Convocar | Revisar la página con el balance y los documentos, y mandar la convocatoria con la anticipación del estatuto. | Todos avisados, con los documentos a mano. |
| 5. Probar un voto | Operador | Trabajo | Votar desde un celular, ver el resultado en la pantalla y anular la prueba. | Se sabe que el voto anda antes de que llegue la gente. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 6. Acreditar | Secretaría | Acreditar | Marcar a cada uno cuando llega, en la puerta o a distancia. | Quién está y cuánto falta para el quórum. |
| 7. Tratar cada punto | Quien preside, Operador | Trabajo | Abrir con quórum, pasar al punto, mostrar el documento y dar la palabra en orden. | Cada punto discutido con sus documentos a la vista. |
| 8. Votar | Quien preside, Socio o propietario, Operador | Trabajo | Abrir la votación, avisar a los que faltan, cerrarla y mostrar el resultado. | El resultado de cada punto, a la vista de todos. |

### Después

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 9. Cortar la grabación | Operador | Terminar | Terminar y comprobar que el archivo se guardó. | La grabación, como respaldo del acta. |
| 10. Hacer el acta | Secretaría, Quien preside | Terminar | Generar el informe, controlar presentes, quórum y votos, y pasarlo a la firma. | El acta lista para firmar. |
| 11. Avisar a los que no fueron | Secretaría | Convocar | Pasar el enlace de la página con los documentos. | Nadie queda sin enterarse. |

**Al final queda:** El acta con presentes, quórum, votos y resultados, y los documentos para los que no fueron.

**Lo que la ventana todavía no hace:**

- **Cargar el padrón:** Anotar quién representa a quién, con su poder.
- **Convocar:** La primera y la segunda convocatoria, cada una con su hora y su quórum.
- **Avisar a los que no fueron:** Los resultados de cada punto en la página.

## OurSummit: un evento, del programa a las charlas publicadas

Que cada orador llegue probado y a horario, y que el público pueda preguntar. [El prompt](../../versiones/conferencias/asistente/es/prompt.md).

- **Productor:** Arma el programa, cita a los oradores y difunde.
- **Moderador:** Presenta, cuida los tiempos y elige las preguntas.
- **Operador:** Maneja escenas, láminas, grabación y transmisión.
- **Orador:** Está en la sala o entra con su enlace.

### Antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 1. Elegir el evento | Productor | Inicio | Elegir charla, panel, webinar o lanzamiento, y decir oradores, orden, tiempos y fecha. | Un proyecto con el programa armado. |
| 2. Sumar las presentaciones | Productor | Preparar | Cargar la presentación de cada orador y comprobar que se lea. | Cada charla con sus láminas. |
| 3. Difundir | Productor | Difundir | Revisar la página con el programa y pasar el enlace. | El público sabe qué hay, a qué hora y por dónde entrar. |
| 4. Probar a cada orador | Operador, Orador | Oradores | Citar a cada uno antes, y probar su cámara, su micrófono y sus láminas. | Ningún orador se prueba al aire. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 5. Dar la bienvenida | Operador, Moderador | Trabajo | Salir al aire con la espera y pasar al moderador a la hora anunciada. | El evento empieza a horario. |
| 6. Llevar cada charla | Orador, Operador | Trabajo | Mostrar al orador con su nombre, pasar las láminas y avisarle cuánto le queda. | Cada charla en su tiempo. |
| 7. Responder al público | Moderador, Operador | Trabajo | Elegir las preguntas, mostrarlas de a una y dar la palabra a quien responde. | Preguntas respondidas, sin repetir. |

### Después

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 8. Terminar | Operador | Terminar | Mostrar el cierre y cortar la transmisión y la grabación. | La grabación completa. |
| 9. Publicar el material | Productor | Difundir | Dejar las presentaciones en la página y agradecer al público y a los oradores. | El material al alcance de todos. |

**Al final queda:** Las charlas grabadas, el material para el público y las preguntas respondidas.

**Lo que la ventana todavía no hace:**

- **Sumar las presentaciones:** Una ficha por orador, con foto, cargo y charla.
- **Difundir:** La inscripción del público en la página.
- **Llevar cada charla:** Un reloj a la vista con lo que le queda al orador. Hoy el aviso se lo manda el asistente.
- **Publicar el material:** El video de cada charla por separado en la página.

## OurShow: un programa, de la idea a los recortes

Salir en vivo con buena imagen y buen sonido, y sacar del vivo material para después. [El prompt](../../versiones/creadores/asistente/es/prompt.md).

- **Conductor:** Es la cara del programa y casi siempre lo maneja a la vez.
- **Moderador:** Si hay: cuida el chat y elige los mensajes que salen.
- **Invitado:** Entra con su enlace desde el navegador.

### Antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 1. Elegir el programa | Conductor | Inicio | Elegir juego, podcast o charla con el chat, o repetir el último, y decir de qué se trata. | Un proyecto con sus escenas. |
| 2. Conectar todo | Conductor | Preparar | Sumar la cámara, el juego o la ventana y el micrófono. | Todo se ve en su escena. |
| 3. Preparar el canal | Conductor | Canal | Conectar la cuenta y poner título, descripción y si es público. | El vivo creado, con su enlace. |
| 4. Probar el sonido | Conductor, Invitado | Invitados | Escuchar la voz, el juego y al invitado, y nivelarlos. | La voz siempre se entiende. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 5. Salir en vivo | Conductor | Trabajo | Empezar con la grabación encendida y cambiar de escena según lo que pasa. | El programa al aire y grabándose. |
| 6. Hablar con el chat | Conductor, Moderador | Trabajo | Leer los mensajes y mostrar en pantalla los que valen. | La gente participa. |
| 7. Guardar los mejores momentos | Conductor | Trabajo | Tocar «Repetir la jugada» o pedirle al asistente que guarde lo último. | Las repeticiones guardadas. |

### Después

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 8. Terminar | Conductor | Terminar | Despedirse, cortar la transmisión y comprobar la grabación. | El vivo cerrado y el archivo guardado. |
| 9. Publicar y recortar | Conductor | Canal | Corregir título y descripción, sumar los capítulos y pedir los recortes. | El programa fácil de encontrar y material para redes. |

**Al final queda:** El vivo publicado, la grabación y los momentos para recortar.

**Lo que la ventana todavía no hace:**

- **Guardar los mejores momentos:** Marcar un momento con un nombre y ver la lista al terminar.

## OurMatch: una fecha, del fixture a la tabla

Que quien no pudo ir a la cancha sepa quién juega, cómo van y cómo fue cada gol. [El prompt](../../versiones/deportes/asistente/es/prompt.md).

- **Operador:** Maneja cámaras, marcador y repeticiones. Muchas veces está solo.
- **Relator:** Relata en la cancha o a distancia, con su enlace.
- **Planillero:** Anota goles, tarjetas y cambios. Si no hay, lo hace el operador.
- **Organizador:** Define los equipos, el fixture y cómo se puntúa.

### Antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 1. Elegir partido o torneo | Organizador, Operador | Inicio | Elegir un partido suelto o una jornada con varios, y decir deporte, lugar y horarios. | Un proyecto con cada partido en orden. |
| 2. Cargar los equipos | Organizador | Marcador | Poner nombre corto, colores y escudo de cada equipo, y la lista de jugadores con su número. | El marcador y los rótulos con los nombres correctos. |
| 3. Armar el fixture | Organizador | Marcador | Cargar quién juega con quién y a qué hora, y cómo se puntúa. | El cartel con los partidos del día. |
| 4. Poner las cámaras | Operador | Preparar | Conectar las cámaras y mirar que ninguna quede de frente al sol. | Cada cámara en su escena. |
| 5. Probar el relato | Relator, Operador | Relato | Pasar el enlace al relator y nivelar su voz con el ambiente. | El relato se entiende sobre la tribuna. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 6. Mostrar la previa | Operador | Trabajo | Salir al aire con los partidos del día y los equipos. | El público sabe qué va a ver. |
| 7. Llevar el partido | Operador, Planillero | Trabajo | Empezar, cambiar de cámara, sumar cada gol y marcar el tiempo de juego. | El marcador siempre al día. |
| 8. Repetir la jugada | Operador | Trabajo | Tocar «Repetición» cuando la pelota está parada. | El gol se ve de nuevo sin perder juego. |
| 9. Cubrir el entretiempo | Operador | Entretiempo | Pasar los patrocinadores, la música y las repeticiones, y volver antes de que empiece el segundo. | Un entretiempo sin pantalla vacía. |

### Después

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 10. Cargar el resultado | Planillero, Operador | Marcador | Marcar «Final» y confirmar el resultado con la planilla del árbitro. | El resultado oficial del partido. |
| 11. Actualizar la tabla y las llaves | Organizador, Operador | Marcador | Sumar los puntos y pasar a los ganadores a la ronda siguiente. | Las posiciones al día en pantalla. |
| 12. Terminar la transmisión | Operador | Terminar | Mostrar el resultado final y cortar la transmisión y la grabación. | El partido completo guardado. |
| 13. Compartir la fecha | Operador | Terminar | Pasar el enlace de la página y las repeticiones de los goles. | El club tiene qué compartir. |

**Al final queda:** El partido transmitido y grabado, el resultado cargado y la tabla al día.

**Lo que la ventana todavía no hace:**

- **Cargar los equipos:** Una ficha por equipo, con jugadores, colores y escudo. Hoy la lista se la pasás al asistente.
- **Armar el fixture:** El fixture como dato, con fase de grupos y llaves. Hoy es un cartel que se escribe a mano.
- **Llevar el partido:** El reloj de juego y la planilla con goleadores, tarjetas y cambios.
- **Cargar el resultado:** Guardar el resultado del partido. Hoy queda solo en el marcador y en la grabación.
- **Actualizar la tabla y las llaves:** La tabla que se calcula sola y el árbol de llaves. Hoy el asistente hace la cuenta y escribe el cartel.
- **Compartir la fecha:** Resultados, tabla y árbol de llaves en la página.

## OurCouncil: una sesión, del orden del día al acta

Llevar una sesión, una comisión, una audiencia o un acto de gobierno según su reglamento, a la vista de los vecinos. [El prompt](../../versiones/gobierno/asistente/es/prompt.md).

- **Secretaría:** Carga el orden del día y los expedientes, acredita y prepara el acta.
- **Presidencia:** Abre la sesión, da la palabra y anuncia las votaciones. Es quien decide.
- **Operador:** Maneja cámaras, rótulos, grabación y transmisión.
- **Integrante:** Ocupa una banca, pide la palabra y vota.

### Antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 1. Elegir qué se convoca | Secretaría | Inicio | Elegir sesión, comisión, audiencia pública o acto, o repetir la anterior, y decir fecha, hora y lugar. | Un proyecto con las partes que pide el reglamento. |
| 2. Cargar el orden del día | Secretaría | Orden del día | Pegar los puntos, en orden, con la mayoría que necesita cada uno. | Los puntos listos para los rótulos, la votación y el acta. |
| 3. Sumar los expedientes | Secretaría | Preparar | Cargar cada expediente o dictamen y relacionarlo con su punto. | Cada punto con sus documentos. |
| 4. Revisar las bancas | Secretaría, Operador | Acreditar | Cargar a los integrantes con su bloque y su banca, y apuntar una cámara a cada una. | La sala como está en la realidad. |
| 5. Ensayar | Operador | Trabajo | Probar micrófonos, cámaras, un integrante a distancia y un voto de prueba, y después anularlo. | Todo probado, sin restos de la prueba. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 6. Acreditar y contar el quórum | Secretaría | Acreditar | Marcar quién llegó, dejar pasar a los que participan a distancia y avisarle a la presidencia si hay quórum. | Los presentes y el quórum, con su hora. |
| 7. Abrir la sesión | Presidencia, Operador | Trabajo | Con la orden de la presidencia, empezar la transmisión y la grabación, y abrir. | La sesión abierta, al aire y grabándose. |
| 8. Tratar cada punto | Presidencia, Operador | Trabajo | Pasar al punto, dar la palabra en orden y mostrar a quien habla con su nombre y su bloque. | Cada punto con sus oradores y su tiempo. |
| 9. Votar | Presidencia, Integrante, Operador | Trabajo | Abrir la votación cuando la presidencia la anuncia, cerrarla y mostrar el resultado que proclama. | El resultado de cada punto, con la mayoría que pedía. |

### Después

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 10. Cortar la transmisión | Operador | Terminar | Cuando la presidencia levanta la sesión, cortar la transmisión y la grabación. | El video completo. |
| 11. Hacer el acta | Secretaría, Presidencia | Terminar | Generar el borrador, controlar presentes, votos y mayorías, y pasarlo a la firma. | El acta lista para firmar. |
| 12. Publicar | Secretaría | Terminar | Dejar en la página el orden del día, los expedientes y el video. | Cualquier vecino puede ver qué se trató. |

**Al final queda:** El acta con presentes, votos y resultados, el video y los expedientes publicados.

**Lo que la ventana todavía no hace:**

- **Sumar los expedientes:** El estado de cada expediente: en comisión, con dictamen o tratado.
- **Votar:** El voto de cada banca sobre el dibujo del recinto.
- **Publicar:** Cómo votó cada banca, punto por punto, en la página.

## OurWorship: una celebración, de las lecturas al enlace para las familias

Acompañar la celebración con las letras, las lecturas y las cámaras, sin distraer a nadie. [El prompt](../../versiones/iglesias/asistente/es/prompt.md).

- **Quien preside:** Decide el orden y las lecturas. Durante la celebración no mira el programa.
- **Música:** Elige las canciones y pasa las letras.
- **Voluntario:** Maneja el programa. Muchas veces es otra persona cada semana.

### Antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 1. Elegir la celebración | Voluntario, Quien preside | Inicio | Elegir misa, culto, casamiento u otra, o repetir la de la semana pasada, y decir el día y la hora. | Un proyecto con los momentos en orden. |
| 2. Cargar las lecturas | Quien preside, Voluntario | Preparar | Sumar las lecturas del día y comprobarlas con quien preside. | Las lecturas correctas, en orden. |
| 3. Ordenar las canciones | Música, Voluntario | Música | Poner las canciones en orden y revisar cada letra, estrofa por estrofa. | Las letras listas, sin errores. |
| 4. Probar cámaras y sonido | Voluntario | Probar | Escuchar el ambón, el coro y la música, y mirar cada cámara. | Se entiende lo que se lee y la música no satura. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 5. Empezar | Voluntario | Trabajo | Salir al aire unos minutos antes, con música o una imagen quieta. | Los que miran desde su casa llegan a tiempo. |
| 6. Pasar letras y lecturas | Voluntario | Trabajo | Mostrar cada estrofa un instante antes de que se cante y cada lectura con quien la lee. | Todos pueden seguir y cantar. |
| 7. Acompañar con las cámaras | Voluntario | Trabajo | Cambiar de cámara despacio. En la consagración, la oración o los votos, dejar una sola, quieta y sin rótulos. | Una transmisión que no distrae. |

### Después

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 8. Terminar | Voluntario | Terminar | Dejar la despedida unos segundos y cortar la transmisión y la grabación. | La grabación completa. |
| 9. Compartir con las familias | Voluntario | Terminar | Pasar el enlace de la grabación. En un casamiento o un bautismo, solo a los invitados. | Quien no pudo ir la puede ver. |

**Al final queda:** La celebración transmitida y grabada, y un enlace para quien no pudo ir.

**Lo que la ventana todavía no hace:**

- **Cargar las lecturas:** Un panel de lecturas del día por fecha. Hoy se las pedís al asistente, que dice de dónde salieron.
- **Ordenar las canciones:** Un cancionero guardado, para no cargar la misma letra cada semana.
- **Compartir con las familias:** La hoja de la celebración, con letras y lecturas, en la página.

## OurClass: una clase, de la planificación al que faltó

Dar una clase a los que están en el aula y a los que están en su casa, y que el que faltó la pueda ver después. [El prompt](../../versiones/maestros/asistente/es/prompt.md).

- **Docente:** Prepara la clase, la da y casi siempre maneja el programa sin ayuda.
- **Ayudante:** Si hay: deja pasar a los que llegan y elige las preguntas.
- **Alumno:** Está en el aula o entra con el enlace desde el navegador.

### Antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 1. Elegir la clase | Docente | Inicio | Elegir clase híbrida, grabada, taller o charla online, o repetir una anterior, y decir materia, tema, curso y duración. | Un proyecto con los temas en orden y su tiempo. |
| 2. Sumar los materiales | Docente | Preparar | Cargar el PDF, las láminas y las lecturas, y decir a qué tema va cada uno. | Cada tema con su material listo para mostrar y para compartir. |
| 3. Cargar la lista del curso | Docente, Ayudante | Asistencia | Pegar los nombres de los alumnos y, si se los invita, su contacto. | La lista para tomar asistencia. |
| 4. Probar imagen, sonido y enlace | Docente | Probar | Mirar la cámara, hablar un minuto y abrir el enlace desde un celular. | Se ve, se escucha y el enlace anda antes de mandarlo. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 5. Tomar asistencia | Docente, Ayudante | Asistencia | Dejar pasar a los que esperan y marcar quién vino, en el aula y en su casa. | La asistencia del día. |
| 6. Dar la clase | Docente | Trabajo | Empezar la clase, pasar las láminas y cambiar de escena entre el docente, la lámina y el pizarrón. | La clase en vivo y grabándose. |
| 7. Responder preguntas | Docente, Ayudante | Trabajo | Elegir una pregunta de la cola y mostrarla en pantalla mientras se responde. | La pregunta y su respuesta quedan en la grabación. |
| 8. Hacer un ejercicio | Docente, Alumno | Trabajo | Proponer un ejercicio o una pregunta con opciones y mostrar cómo respondió el curso. | Se ve qué se entendió y qué hay que repasar. |

### Después

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 9. Cortar la grabación | Docente | Terminar | Terminar la clase y comprobar que el archivo se guardó. | La grabación completa en la computadora. |
| 10. Dejar todo para el que faltó | Docente | Terminar | Revisar la página de la clase y pasar el enlace al curso. | Una página con los temas y los materiales. |

**Al final queda:** La clase grabada por temas, la asistencia tomada y los materiales en una página para el curso.

**Lo que la ventana todavía no hace:**

- **Tomar asistencia:** Marcar presentes solos a los alumnos de la lista que entran con el enlace.
- **Hacer un ejercicio:** Una pieza para lanzar el ejercicio y ver las respuestas. Hoy se le pide al asistente, que abre una votación.
- **Dejar todo para el que faltó:** La grabación separada por tema dentro de la página de la clase.

## OurMeet: una reunión, de la invitación a los acuerdos

Que los de la mesa y los que están lejos trabajen juntos, y que lo acordado no se pierda. [El prompt](../../versiones/reuniones/asistente/es/prompt.md).

- **Organizador:** Convoca, comparte el enlace y maneja el programa.
- **Participante:** Está en la mesa o entra con el enlace.

### Antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 1. Elegir la reunión | Organizador | Inicio | Elegir reunión chica, sala y remotos, directorio o presentación a un cliente, y decir fecha, hora y temas. | Un proyecto con los temas y su tiempo. |
| 2. Sumar los documentos | Organizador | Preparar | Cargar la minuta anterior, los números y lo que se va a mostrar. | Los documentos a mano, cada uno en su tema. |
| 3. Pasar el enlace | Organizador | Invitar | Mandar el enlace a cada persona con el día y la hora. | Todos saben cuándo es y por dónde entrar. |
| 4. Probar la sala | Organizador | Probar | Mirar la cámara y comprobar que los remotos no se escuchen con eco. | La sala lista antes de que llegue la gente. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 5. Dejar entrar | Organizador | Invitar | Aceptar a los que esperan. En una reunión reservada, comprobar quién es cada uno. | Está quien tiene que estar. |
| 6. Tratar los temas | Organizador, Participante | Trabajo | Empezar, pasar de tema y mostrar a quien habla, el documento o la pantalla compartida. | Cada tema tratado, en su tiempo. |
| 7. Anotar los acuerdos | Organizador | Trabajo | Decir en cada tema qué se decidió, quién lo hace y para cuándo. | La lista de acuerdos. |

### Después

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 8. Cortar la grabación | Organizador | Terminar | Terminar y comprobar que el archivo se guardó. | La grabación, si se decidió grabar. |
| 9. Repartir la minuta | Organizador | Terminar | Pedirle la minuta al asistente, corregirla y mandarla con los documentos. | Todos tienen lo acordado por escrito. |

**Al final queda:** La reunión grabada, si se quiere, y una minuta con acuerdos, responsables y fechas.

**Lo que la ventana todavía no hace:**

- **Tratar los temas:** Cargar la lista de temas en la ventana: hoy los temas son los bloques del guion que arma el asistente.
- **Anotar los acuerdos:** Una pieza para anotar acuerdos con responsable y fecha. Hoy se los dictás al asistente, que los suma a la minuta.

## OurSigns: las pantallas de un lugar, del cartel al cambio de todos los días

Que cada televisor muestre lo correcto sin que nadie tenga que estar pendiente. [El prompt](../../versiones/senaletica/asistente/es/prompt.md).

- **Encargado:** Decide qué se muestra y avisa los cambios.
- **Quien instala:** Conecta los televisores y la red. Interviene al principio.
- **Mostrador:** Cambia un precio, un aviso o el turno durante el día.

### Antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 1. Elegir qué se muestra | Encargado | Inicio | Elegir carteles, menú y precios o sala de espera, y contar cuántas pantallas hay y dónde. | Un proyecto con sus carteles. |
| 2. Sumar imágenes y videos | Encargado | Preparar | Cargar las fotos, los videos y el logo. | El material listo. |
| 3. Escribir los carteles | Encargado | Carteles | Poner productos y precios, avisos u horarios, y leerlos de nuevo antes de mostrarlos. | Textos y precios sin errores. |
| 4. Conectar los televisores | Quien instala | Pantallas | Buscar los televisores, ponerles nombre por el lugar y elegir qué muestra cada uno. | Cada televisor con su cartel. |
| 5. Preparar los QR | Encargado | Códigos QR | Armar los códigos y probarlos con un celular antes de imprimirlos. | Códigos que andan, impresos o en pantalla. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 6. Mostrar los carteles | Encargado | Trabajo | Tocar «Mostrar los carteles» y recorrer el lugar para ver que se lean de lejos. | Las pantallas funcionando. |
| 7. Cambiar algo | Mostrador, Encargado | Trabajo | Pedirle el cambio al asistente o tocar la escena, y mirar cómo quedó. | El cambio en todas las pantallas. |
| 8. Llamar un turno | Mostrador | Trabajo | En una sala de espera, mostrar el número y a dónde va. Nunca nombres completos ni motivos. | La gente sabe cuándo pasar y a dónde. |

### Después

| Paso | Quién | Pantalla | Qué se hace | Qué queda |
|---|---|---|---|---|
| 9. Mirar que todo ande | Mostrador | Trabajo | Al abrir y al cerrar, revisar que no haya un televisor apagado. | Ninguna pantalla en negro. |
| 10. Renovar los carteles | Encargado | Carteles | Sacar lo vencido y repetir un cartel de otra temporada. | Nada viejo en pantalla. |

**Al final queda:** Todas las pantallas al día, y cada cambio hecho en un minuto.

**Lo que la ventana todavía no hace:**

- **Escribir los carteles:** Una lista de precios que se edita como una planilla.
- **Cambiar algo:** Programar cambios por día y hora desde la ventana.
- **Llamar un turno:** Un botón para llamar al siguiente. Hoy se le pide al asistente.
