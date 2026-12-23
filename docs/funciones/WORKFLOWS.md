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

Dar una clase a los que están en el aula y a los que están en su casa, sin mostrar a ningún alumno a quien no corresponde, y que el que faltó la pueda recuperar. [El prompt](../../versiones/maestros/asistente/es/prompt.md).

- **Docente:** Prepara la clase, la da y casi siempre maneja el programa sin ayuda, de pie y con los alumnos adelante.
- **Ayudante:** Si hay: toma asistencia, deja pasar a los que llegan y elige las preguntas.
- **Alumno en el aula:** Mira el proyector y contesta con el celular.
- **Alumno en su casa:** Entra con el enlace desde el navegador, muchas veces con un celular y poca señal.
- **El que faltó:** Quiere solo la parte que se perdió, sin pedirle nada a nadie.
- **Familia:** Pregunta qué hay de tarea y para cuándo.
- **Preceptoría:** Necesita la asistencia del día para el registro de la escuela.
- **Dirección:** Cuida la imagen de los menores y decide qué se graba y quién lo ve.

### Días antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 1. Armar la clase | Docente | Inicio | Elegir clase híbrida, grabada, taller o charla online. También se le puede escribir al asistente: materia, tema, curso y cuántos minutos. | La clase queda guardada, con sus temas en orden y el tiempo de cada uno. | Una tarjeta de «Empezar una clase», o la frase para el asistente. | En «Trabajo», la columna «Temas» muestra los temas y los minutos. Sumados dan lo que dura la hora. |
| 2. Sumar los materiales | Docente | Preparar | Arrastrar el PDF, la presentación, la guía o la planilla. A cada uno, ponerle un título que entienda un alumno y decir a qué tema corresponde. | Los materiales están listos para mostrarlos en clase, y el curso los encuentra ordenados por tema. | «Agregar documentos…» en «Materiales». En lo que es solo tuyo, como las respuestas, apagá «Público en la web del evento». | «¿Está todo listo?», en «Probar», dice cuántos hay. Lo que apagaste dice «privado». |
| 3. Dejar la tarea | Docente | Preparar | Escribir el tema, qué van a saber al terminar y qué hay de tarea: qué hacer, para cuándo y qué llevar. Una tarea por renglón, con palabras que entienda una familia. | La tarea sale en la página de la clase, con su fecha, y cada alumno la puede tildar en su celular. | En «La clase y la tarea»: el renglón, la fecha en la lista de días y «Agregar». | La tarea queda en la lista con su día, por ejemplo «Para el lunes 28 de diciembre». |
| 4. Pegar la lista del curso | Docente, Ayudante | Asistencia | Copiar los nombres de la planilla de la escuela y pegarlos. Se hace una vez por curso. Los nombres quedan en la computadora y no salen en la página. | La lista queda en orden alfabético, con dos botones por alumno. | Pegar en el recuadro y «Usar esta lista». | El botón dice cuántos nombres leyó. Tiene que ser la cantidad de alumnos del curso. |
| 5. Acordar qué se graba y quién lo ve | Dirección, Docente | Preparar | La dirección confirma qué familias autorizaron la imagen de sus hijos y si la clase se puede grabar o transmitir. Si falta un permiso, la cámara toma solo al docente y al pizarrón, y al alumno que pregunta no se lo muestra. | El docente sabe, antes de empezar, a quién no puede mostrar. | Nada en el programa: es un acuerdo escrito de la escuela. | La dirección lo dejó por escrito. El programa no pide ni controla permisos. |
| 6. Conectar YouTube, solo si se va a transmitir | Docente | Salir en vivo | Los alumnos que están en su casa entran con el enlace de la clase y no necesitan YouTube. Transmitir sirve para que miren muchos más, sin hablar. Se conecta una sola vez, con la cuenta de la escuela y no con la personal, y se pide la habilitación en youtube.com/features. | El programa puede crear vivos en el canal de la escuela. | «Salir en vivo», «+ YouTube» y «Conectar». Se abre el navegador y ahí se acepta. | Al lado de la cuenta se lee el nombre del canal de la escuela. La primera habilitación puede tardar hasta 24 horas. |
| 7. Programar el vivo, no listado | Docente | Salir en vivo | Crear el vivo con el tema, el día y la hora, como «No listado»: lo ve quien tenga el enlace y no aparece en las búsquedas. «Privado» no sirve, porque con el enlace no se entra. «Público» no se usa cuando hay menores. | El vivo existe y su enlace está solo en el grupo del curso. | «Salir en vivo», «+ YouTube», «Crear uno nuevo…» y «Crear y asignar». Después, «Copiar enlace». | En la lista dice «No listado» al lado del título. El enlace se abre en un celular con otra cuenta. |

### Una hora antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 8. Mirar si está todo listo | Docente | Probar | Hablar como en clase y leer la lista. Lo que tiene un tilde ya está; lo que tiene un signo de admiración dice qué hacer. Alcanza con cinco minutos entre un curso y otro. | Micrófono, cámara, enlace, lista, materiales y lugar para grabar, revisados sin tocar nada. | Nada: la lista se completa sola. Si querés, «Grabar sola al empezar la clase». | Arriba dice «6 de 6». |
| 9. Mandar el enlace a los que están en su casa | Docente, Alumno en su casa | Probar | Pasar el enlace por el grupo del curso y pedir que cada uno entre con su nombre y apellido: así quedan presentes solos. | El alumno toca el enlace y entra desde el navegador del celular, sin instalar nada. | «Copiar el enlace» en «¿Está todo listo?». | Probalo con tu celular, con los datos y sin el wifi de la escuela: aparecés en «En casa». |
| 10. Probar la transmisión | Docente | Salir en vivo | Solo si se transmite. Revisar que el vivo elegido sea el de hoy y que diga «No listado». Grabar un minuto y escucharlo con auriculares. | Imagen, sonido y destino correctos antes de que entren los alumnos. | «Salir en vivo» para ver los destinos, y «Grabar» para el minuto de prueba. | La grabación se ve y se oye bien, y está tildado solo el vivo de hoy. |
| 11. Abrir el vivo con la placa de espera | Docente | Salir en vivo | Solo si se transmite. Diez minutos antes, empezar con la placa «La clase ya empieza». Tapa la imagen y no el sonido: con el micrófono abierto se escucha lo que se habla en el aula. | El que entra ve que está en el lugar correcto y no ve el aula todavía. | Silenciar el micrófono en «Sonido». Después «Salir en vivo», «Empezar con la placa de espera» y «Empezar la señal». | El destino dice «en vivo» y «recibe la señal», y en el celular se ve la placa sin sonido. |

### Durante la clase

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 12. Tomar asistencia | Docente, Ayudante | Asistencia | Los que entran desde su casa con su nombre se marcan solos. Marcar a todos los demás como presentes en el aula, de un toque, y después desmarcar a los que faltaron. Si alguien entró como «iPhone de Ana», elegir quién es. | La asistencia del día, con quién estuvo en el aula y quién en su casa. | «Los demás están en el aula». Después, el botón verde del que faltó, para desmarcarlo. | Arriba dice, por ejemplo, «33 de 35 · 5 en su casa». Contá las sillas: tiene que dar. |
| 13. Empezar la clase | Docente | Trabajo | Un solo botón pone el primer tema y empieza a grabar. | La clase corre, los alumnos que están en su casa la ven y queda grabada. | «Empezar la clase». | Arriba dice «Graba» y corre el tiempo. |
| 14. Explicar con láminas y pizarrón | Docente, Alumno en el aula, Alumno en su casa | Trabajo | Pasar las láminas y cambiar entre el docente, la lámina y el pizarrón. Lo que está en «Lo que se ve» es lo que ven todos, en el aula y en su casa. | El curso sigue el tema y el docente ve cuál viene. | «Siguiente lámina», o la miniatura de la escena. | El tema en curso está marcado en «Temas». Preguntale a uno de los que están en su casa si se lee la letra más chica. |
| 15. Dar la palabra al que está en su casa | Docente, Ayudante, Alumno en su casa | Trabajo | El alumno toca la mano en su celular. El docente lo ve arriba de «En casa» y le da la palabra: se lo ve y se lo escucha en el aula. | El que está en su casa participa igual que el del aula. | «Dar la palabra» y, cuando terminó, «Terminó». | El renglón se pone verde y dice «Habla…». |
| 16. Responder preguntas escritas | Docente, Ayudante, Alumno en su casa | Trabajo | El que no tiene buena señal o no se anima a hablar escribe la pregunta. Entre los que tienen la misma duda la votan. El docente responde y la descarta. | Las dudas se responden en orden, sin perder ninguna. | «Mostrarla» y, al terminar, «Respondida» o «Descartar». | La pregunta respondida sale de la lista. |
| 17. Preguntarle a todo el curso | Docente, Alumno en el aula, Alumno en su casa | Trabajo | Preguntar si se entendió, o hacer una pregunta con opciones. Los del aula y los de su casa contestan con el celular, sin poner su nombre. | El docente ve cuántos entendieron y decide si repasa. Al cerrar, los que contestaron ven los totales, sin nombres. | «¿Se entendió?», «A, B, C o D» u «Otra…». Después, «Cerrar y ver». | «Contestaron 20» sube mientras responden. Si queda en cero, «Copiar el enlace para contestar» y mandalo al grupo. |
| 18. Dar una consigna con tiempo | Docente, Alumno en el aula, Alumno en su casa | Trabajo | Escribir qué tienen que hacer y elegir los minutos. En la página de la clase, cada alumno ve la consigna y cuánto falta. | Los del aula y los de su casa trabajan con el mismo reloj, y el docente camina entre los bancos. | «Consigna…», el texto y «5 min», «10 min» o «15 min». Si hace falta, «2 minutos más». Al final, «Listo». | Se lee «Quedan 4:59» y baja. En el celular de un alumno se ve lo mismo. |
| 19. Elegir quién contesta | Docente, Alumno en el aula | Trabajo | Que elija el programa, entre los presentes y sin repetir hasta que pasen todos. Así no contestan siempre los mismos. El nombre lo ve solo el docente: no sale en la página ni en la grabación. | Un alumno distinto cada vez. | «¿Quién contesta?». | Dice «Le toca a…». Si pide tomar asistencia, todavía no hay presentes. |
| 20. Sacar la placa cuando empieza la clase | Docente | Salir en vivo | Solo si se transmite. Con la cámara puesta en el docente y no en los alumnos, abrir el micrófono y sacar la placa. | Los que miran ven y oyen la clase desde el principio. | Abrir el micrófono en «Sonido», y después «Salir en vivo» y «Empezar de verdad». | El botón de arriba cuenta el tiempo en rojo. En el celular, con auriculares, se ve y se oye. |
| 21. Mirar que siga saliendo | Docente, Ayudante | Salir en vivo | Solo si se transmite. Mirar el botón al cambiar de tema. Si hay ayudante, mira el celular. El docente no lee el chat de YouTube: las preguntas entran por la clase. | Un problema se ve antes de que lo avise una familia. | El botón «En vivo», que muestra el destino. | El botón está rojo, no amarillo, y el destino dice «en vivo». |

### Si algo sale mal

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué se ve | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|---|
| 22. Tapar la clase | Docente | Trabajo | Tapar primero y resolver después. La transmisión y la grabación quedan en negro y sin sonido hasta volver. | Lo que no tenía que verse deja de verse enseguida. | Se ve a un alumno sin permiso, hay una pelea, alguien se descompone o aparece algo privado en la pantalla. | «Tapar la clase» y, cuando pasó, el mismo botón: «Volver a mostrar». | «Lo que se ve» queda negro y el botón está rojo. Lo que ya se grabó no se borra: anotá el minuto. |
| 23. No se escucha al docente | Docente, Alumno en su casa | Dar la clase | Parar un momento. Fijarse que el micrófono esté enchufado y sin silenciar. Si no vuelve, usar el micrófono de la computadora y hablar cerca. | Los que están en su casa vuelven a escuchar. | Los que están en su casa escriben que no escuchan, o la barra del micrófono no se mueve. | El micrófono, en «Sonido» de «Probar». | La barra del micrófono se mueve al hablar y uno de los que están en su casa lo confirma. |
| 24. A un alumno se le cortó | Docente, Alumno en su casa | Trabajo | Seguir con la clase. El alumno vuelve a tocar el mismo enlace. Si su señal no da, que apague su cámara y pregunte por escrito. | El alumno vuelve sin frenar al resto, y sigue presente en la lista. | En «En casa» dice «A … se le cortó». | Nada, o «Dejar pasar» si vuelve a esperar. | El aviso «A … se le cortó» desaparece. |
| 25. El proyector no anda | Docente, Alumno en el aula | Trabajo | Dar la clase igual: los del aula abren los materiales en el celular desde la página, y los de su casa no notan nada. Revisar el cable en el recreo. | La clase no se frena por el proyector. | La pared queda en azul o en negro, pero en la computadora la clase se ve. | «Copiar el enlace de la clase», en «Terminar». | Un alumno del aula abrió la guía en su celular. |
| 26. Se cortó internet | Docente, Alumno en su casa | Trabajo | Seguir con los del aula: la grabación queda en la computadora y no necesita internet. Si no vuelve en unos minutos, compartir los datos del celular. Avisar por el grupo que después van a tener la clase. | El curso no pierde la hora y los de su casa la ven después. | A todos los de su casa se les corta a la vez. | Nada en el programa. | Arriba sigue corriendo el tiempo de «Graba». |
| 27. Se corta la transmisión | Docente | Salir en vivo | Solo si se transmite. No tocar nada: vuelve a conectar sola y la grabación sigue. Dar la clase. Si no vuelve en unos minutos, avisar por el grupo que la grabación se manda después. | La transmisión vuelve al mismo enlace y no se pierde nada de la grabación. | El botón «En vivo» se pone amarillo y dice «Reconectando», o avisan que no se ve. | Nada al principio. Si hay que explicar, la placa «Dificultades técnicas» en «Salir en vivo». | El botón vuelve a rojo y en el celular se ve otra vez. |

### Al terminar

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 28. Terminar el vivo | Docente | Salir en vivo | Solo si se transmite. Despedirse, poner la placa y contar quince segundos por el atraso. Después terminar, antes de que los alumnos se levanten y pasen frente a la cámara. | El vivo queda cerrado y nadie ve el aula después de la clase. | «Salir en vivo», «Poner la placa» y después «Terminar». | El botón vuelve a decir «Salir en vivo» y en el celular YouTube muestra que terminó. |
| 29. Dejar de grabar | Docente | Terminar | Dejar de grabar al terminar de hablar y antes del recreo, para que no queden conversaciones de los alumnos. | El video queda guardado en la computadora. | «Dejar de grabar». | El renglón cambia a «No se está grabando». |
| 30. Pasarle la asistencia a preceptoría | Preceptoría, Docente | Asistencia | Copiar la asistencia y pegarla en un mensaje o en la planilla. Sale con el día, el curso, el nombre, presente o ausente, si estuvo en su casa y a qué hora se lo marcó. Preceptoría la pasa a su registro. | Preceptoría recibe la asistencia el mismo día, sin pedirla. | «Copiar para preceptoría». | Pegada en una planilla, cada dato cae en su columna. |

### Después

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 31. Dejarle la clase al que faltó | Docente, El que faltó | Terminar | Revisar qué materiales se ven y pasar el enlace. El que faltó abre la página en el celular, lee los temas, baja la guía y ve la tarea. Si se le manda el video, van también los minutos de cada tema: así mira solo lo que se perdió. | El que faltó tiene los temas, los materiales y la tarea en un solo lugar. | «Copiar el enlace de la clase» y «Copiar los minutos de cada tema». | Abrí el enlace en tu celular, con los datos: se ven los temas y se bajan los materiales. No aparece ningún nombre de alumno. Lo que escribiste vos en un título o en un archivo sí se ve. |
| 32. Contestar «¿qué hay de tarea?» | Familia, Docente | Terminar | Mandar el mismo enlace al grupo de las familias. Se abre sin registrarse ni instalar nada. | La familia lee la tarea sola, sin escribirle al docente a la noche. | «Copiar el enlace de la clase». | Una persona que no conoce el programa encuentra la tarea en menos de un minuto. |
| 33. Revisar lo que quedó en YouTube | Docente, Dirección | Salir en vivo | Abrir el video, ver que siga «No listado» y mirar los minutos en que se movió la cámara. Si se ve o se nombra a un alumno sin permiso, pasarlo a «Privado» y avisar a la dirección. Lo mismo vale para una grabación subida a mano. | Queda publicado solo lo que la escuela puede mostrar. | El enlace del vivo, en el navegador. La visibilidad se cambia en YouTube Studio. | El enlace se abre desde otra cuenta y el video no aparece al buscarlo en YouTube. |
| 34. Repetir la clase para otro curso | Docente | Preparar | Copiar la clase, abrir la copia y cambiar la lista. Antes de pasar el enlace, borrar en la copia lo del otro curso: las grabaciones, las preguntas y la asistencia. | La misma clase, con sus temas y materiales, lista para el otro curso. | «Duplicar» en «Tus clases». En la copia, «Asistencia» y «Empezar de cero». | En la copia, la asistencia dice «0 de…», los temas vuelven al primero y la página no muestra preguntas viejas. |

**Al final queda:** La clase grabada, la asistencia entregada y los materiales y la tarea en una página para el curso.

**Lo que la ventana todavía no hace:**

- **Dejarle la clase al que faltó:** La página publicada con la computadora apagada: hoy funciona mientras la del docente esté prendida. Y un archivo de video por tema: hoy es uno solo, con el minuto de cada uno.
- **Repetir la clase para otro curso:** Una copia para otro curso que deje afuera sola las grabaciones, las preguntas y la lista: «Duplicar» copia todo.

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
