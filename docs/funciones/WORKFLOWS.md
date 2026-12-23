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

## OurSummit: un congreso, del programa a cada charla publicada

Que cada orador llegue probado, que un atraso no arrastre el día y que quien mira de lejos no se pierda nada. [El prompt](../../versiones/conferencias/asistente/es/prompt.md).

- **Productor:** Arma el programa, cita a los oradores, difunde y responde por el resultado.
- **Operador:** Maneja la agenda, las escenas, el sonido, la grabación y la transmisión.
- **Moderador:** Presenta, cuida los tiempos y elige las preguntas.
- **Orador en la sala:** Habla con sus láminas y el reloj enfrente.
- **Orador a distancia:** Entra con su enlace desde donde esté.
- **Intérprete:** Traduce en vivo las charlas en otro idioma.
- **Público:** Está en la sala o mira desde su casa, y pregunta desde el teléfono.
- **Auspiciante:** Quiere saber cuántas veces y cuánto tiempo se vio su marca.

### Días antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 1. Crear el evento | Productor | Inicio | Elegir charla con público, panel, webinar o lanzamiento. Un congreso de varios días va en un solo evento: los días y las salas se cargan en el programa. | Un evento con sus escenas y su carpeta. | Una plantilla en «Empezar un evento». | Arriba se lee el nombre del evento. |
| 2. Cargar el programa | Productor | Preparar | Pegar la planilla con hora, minutos, quién habla, título, cargo y sala. Escribir cada nombre y cargo como los mandó el orador. Dejar cinco minutos entre charlas y cargar las pausas, que son las que absorben los atrasos. | El programa entero, por día y por sala. | «Pegar el programa» y «Cargar». Para corregir una, tocarla. | La última charla de cada día termina a la hora prevista y ningún nombre quedó cortado. |
| 3. Decidir qué se puede correr y qué no | Productor, Moderador | Preparar | Marcar como fijo lo que no se mueve, como una conexión con otro país o un acto oficial. Decir cuántos minutos de cada charla son para preguntas: de ahí se recupera tiempo si algo se atrasa. | El programa sabe qué correr y qué cuidar. | La charla, «No se puede correr de hora» y «De esos, para preguntas». | En la ficha de la charla fija, la casilla está tildada. |
| 4. Citar a los oradores | Productor, Orador en la sala, Orador a distancia, Intérprete | Oradores | Pedir a cada uno la presentación, el permiso para publicarla y para publicar su video, y darle día y hora de prueba. Avisar al intérprete qué charlas son en otro idioma y mandarle las láminas antes. | Todos saben cuándo hablan, cuánto tienen y qué tienen que mandar. | El contacto de cada uno está en su ficha. El mensaje se le puede pedir al asistente. | Cada orador contestó. Los que no, siguen en «Faltan». |
| 5. Juntar las presentaciones | Productor, Operador | Oradores | Sumar cada archivo en PDF, abrirlo y mirar que las letras y las imágenes estén. Marcar cómo está cada uno. La página no muestra ninguna sin permiso. | Cada charla con sus láminas revisadas. | En «Preparar», «Presentaciones y documentos», y en la charla, «Presentación». Después, «Llegaron» o «Probadas» en la ficha del orador. | El título de la lista dice a cuántos falta revisar. |
| 6. Publicar la página del evento | Productor | Difundir | Generar la página y leerla entera en un teléfono: programa por sala, oradores, cómo llegar y auspiciantes. Cada persona puede marcar las charlas que le interesan y agendarlas. | Una dirección con el programa, que después sigue el evento en vivo. | «Generar la página web» y «Abrir». | En el teléfono, el programa se ve completo y los nombres están bien. |
| 7. Abrir la inscripción | Productor, Público | Difundir | Prender la inscripción y poner el cupo de la sala. La persona deja nombre y correo. La lista no se publica. | Una lista de quiénes vienen. | «Recibir inscripciones en la página» y «Cupo». | Al inscribirse desde un teléfono, el número de la lista sube en uno. |
| 8. Cargar a los auspiciantes | Productor, Auspiciante | Difundir | Sumar a cada auspiciante y acordar por escrito cuántas veces y cuánto tiempo se ve su logo. | Cada uno sale en la página y tiene su cuenta en cero. | «Nombre del auspiciante», «Sumar» y «Poner sus enlaces». | La página muestra a todos en «Con el apoyo de». |
| 9. Conectar la cuenta donde se transmite | Operador | Salir en vivo | Conectar la cuenta de YouTube del congreso, una sola vez, y pedir la habilitación para transmitir en youtube.com/features. Para Twitch u otro sitio, usar su servidor y su clave. | El programa puede crear vivos en esa cuenta y mandarles la señal. | «Salir en vivo», «+ YouTube» y «Conectar». Se abre el navegador y ahí se acepta. Para Twitch, «+ Otro (servidor y clave)». | Al lado de la cuenta se lee el nombre del canal. La primera habilitación de YouTube puede tardar hasta 24 horas. |
| 10. Programar un vivo por día | Operador, Productor | Salir en vivo | Crear un vivo para cada día del congreso, con el nombre, el día y la fecha en el título, y elegir quién lo ve. Un vivo por día hace que el video quede corto y fácil de encontrar. Este programa transmite una sala por computadora: la segunda sala necesita otra, con su propio vivo. | Un enlace por día, listo para mandar a los inscriptos y a la prensa. | «Salir en vivo», «+ YouTube», «Crear uno nuevo…» y «Crear y asignar». Después, «Copiar enlace». | Cada vivo aparece en la lista con su día y quién lo ve. El enlace se abre en un teléfono con otra cuenta. |
| 11. Probar a los que hablan a distancia | Operador, Orador a distancia | Oradores | Un día antes, a la misma hora de la charla: que entre con su enlace, comparta las láminas y hable un minuto. Pedir auriculares, cable de internet y una luz de frente. Acordar un teléfono por si se corta. | Se sabe quién llega bien y a quién hay que ayudar. | «Enlace para oradores», «Admitir» y, en su ficha, «Anda bien» o «Tiene un problema». | El orador se ve y se oye sin eco, y en su ficha dice «Listo ✓». |

### Una hora antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 12. Revisar la sala | Operador | Oradores | Micrófono por micrófono, la cámara, las láminas en la pantalla grande y el control para pasarlas. Con dos salas, repetirlo en cada una. | La sala lista antes de que entre gente. | «Sonido» y las escenas. | Cada micrófono mueve su medidor y se oye en la sala. |
| 13. Poner el reloj frente al orador | Operador, Orador en la sala, Orador a distancia | Oradores | Abrir el reloj de la sala en una tableta o un televisor que el orador vea sin girar la cabeza. A quien habla a distancia, mandarle el enlace. | El orador sabe solo cuánto le queda. | «Reloj del orador»: «QR para la sala» o «Copiar para quien está lejos». | El reloj dice qué charla sigue y a qué hora. |
| 14. Probar a los oradores del día | Operador, Moderador, Orador en la sala | Oradores | Con cada uno: micrófono puesto, dos láminas para adelante y una para atrás, y cómo se pronuncia su nombre. Mostrarle el reloj y contarle que se pone amarillo a los cinco minutos. | Nadie se prueba con público. | «Probadas» y «Anda bien» en cada ficha. | La lista dice «Todos listos», o quedan arriba los que faltan. |
| 15. Preparar al intérprete | Intérprete, Operador | Oradores | Entrar con su enlace, con auriculares, y probar que oye al orador y no a sí mismo. Acordar una seña para pedir que el orador hable más despacio. | El intérprete oye limpio y sabe qué charlas le tocan. | «Enlace para oradores» y «Admitir». | Traduce un minuto de prueba y del otro lado se entiende. |
| 16. Probar antes de que haya público | Operador | Salir en vivo | Revisar que el vivo elegido sea el de hoy y no el de ayer, que haya internet por cable y espacio en el disco para todo el día. Grabar un minuto con láminas y un micrófono abierto, y escucharlo. | Imagen, sonido y destino correctos antes de salir. | «Salir en vivo» para ver los destinos, y «Grabar» para el minuto de prueba. | La grabación se ve y se oye bien, y en la lista está tildado solo el vivo de hoy. |
| 17. Empezar la señal con la placa de espera | Operador | Salir en vivo | Quince minutos antes de la apertura, empezar a transmitir con la placa puesta y «Grabar también» tildado: de esa grabación sale después el video de cada charla. Los micrófonos quedan cerrados, porque la placa tapa la imagen y no el sonido. | El vivo está abierto y muestra la placa. | «Salir en vivo», «Empezar con la placa de espera», «Grabar también» y «Empezar la señal». | Cada destino dice «en vivo» y «recibe la señal». En el teléfono se ve la placa: llega con unos segundos de atraso, es normal. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 18. Empezar de verdad | Operador, Moderador | Salir en vivo | Con el moderador en su lugar, poner la escena del orador, abrir los micrófonos y sacar la placa. Recién ahí el moderador saluda. | El público ve y oye la apertura, y queda grabada. | «Salir en vivo» y «Empezar de verdad». | El botón de arriba cuenta el tiempo en rojo y dice que graba. En el teléfono, con auriculares, se ve y se oye. |
| 19. Empezar cada charla | Operador, Moderador | Trabajo | Cuando el moderador termina de presentar, empezar la charla. Arranca el reloj del orador, sale su nombre en pantalla y la página dice que habla. Con dos salas a la vez, elegir arriba de la agenda la que se transmite. | El reloj, el nombre y la página siguen a la misma charla. | «Empezar la charla que sigue». | La agenda muestra «Le quedan» y el nombre en pantalla es el correcto. |
| 20. Llevar la charla | Orador en la sala, Orador a distancia, Operador | Trabajo | El orador habla mirando el reloj. El operador pasa las láminas y alterna entre el orador, las láminas y los dos juntos. Quien está a distancia comparte su pantalla o pide que le pasen las láminas. | Se ve lo que el orador está contando. | «Siguiente» en «Láminas» y las escenas de abajo. | La lámina en pantalla es la que nombra el orador. |
| 21. Cuidar el tiempo | Moderador, Orador en la sala | Trabajo | A los cinco minutos del final el reloj se pone amarillo, y rojo si se pasa. El moderador se para donde el orador lo vea. Si la charla lo vale, darle cinco minutos: la agenda corre lo que sigue y la página lo avisa. | Cada charla termina a horario, o todos saben cuánto se corrió. | «+5 min», o nada. | Las horas de lo que sigue se corrigen solas y la anterior queda tachada. |
| 22. Preguntar desde la sala o desde casa | Público | Preguntas | Abrir la página en el teléfono, escribir la pregunta y votar las de otros. No hace falta cuenta ni instalar nada. | La pregunta le llega al moderador. | En la página, «Hacer una pregunta». | La pregunta aparece en la lista de «Preguntas del público». |
| 23. Elegir y responder preguntas | Moderador, Operador | Preguntas | Juntar las repetidas, descartar los insultos y elegir tres. Leerlas en voz alta: en la sala no todos ven la pantalla. Empezar por una de quien mira desde su casa. | Preguntas de la sala y de afuera, sin repetir. | «Mostrarla» y, contestada, «Respondida». | La pregunta en curso está resaltada y las contestadas salen de la lista. |
| 24. Terminar la charla | Operador, Moderador | Trabajo | Con el aplauso, terminar la charla. Queda anotado dónde está en la grabación. Si todavía le queda tiempo, el programa pregunta antes. | La agenda pasa a lo que sigue y el video de la charla ya tiene principio y final. | «Terminar la charla». | La charla queda apagada en la agenda y el botón ofrece la que sigue. |
| 25. Mostrar a los auspiciantes y contarlos | Operador, Auspiciante | Terminar | Poner la escena de auspiciantes en las pausas y entre charlas. Tocar cuando cada logo entra y cuando sale: el programa no lo reconoce solo. | La cuenta de veces y minutos de cada uno. | «Entró en pantalla» y, al sacarlo, «Se está viendo». | El tiempo de ese auspiciante corre mientras el botón está rojo. |
| 26. Hacer una pausa sin cortar el vivo | Operador, Moderador | Salir en vivo | El moderador dice a qué hora se vuelve. Al empezar la pausa en la agenda, la placa sale sola con la hora de volver; cerrar los micrófonos, porque la placa no tapa el sonido. La transmisión y la grabación siguen. Al empezar la charla siguiente, la placa se va sola. | Quien mira de lejos sabe que es una pausa y cuándo se vuelve. | «Empezar la pausa». Para otro texto, «En vivo» y «Poner la placa». | En el teléfono se ve la placa y no se oye la sala. La página muestra la hora de la próxima charla. |
| 27. Mirar que siga saliendo | Operador | Salir en vivo | En cada cambio de charla, mirar el estado de los destinos y el teléfono con auriculares. Una sola persona mira el chat de YouTube y le pasa las preguntas al moderador. | Un problema se ve antes de que lo avise el público. | El botón «En vivo», que muestra cada destino. | El botón está rojo, no amarillo, y cada destino dice «en vivo». |

### Imprevistos

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué se ve | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|---|
| 28. Todo viene atrasado | Moderador, Operador, Productor | Trabajo | Mirar qué absorben las pausas. Si no alcanza, sacar minutos de las preguntas de las charlas que vienen, nunca de la exposición, y avisarles a esos oradores. Lo último es suspender una charla, y lo decide el productor. | El día termina a horario o con un atraso conocido. | Arriba de la agenda dice «min tarde» y las horas de lo que sigue salen en amarillo. | «Recuperar con las preguntas». Para suspender una, «No se hace» en su ficha. | La última charla del día vuelve a su hora, sin una hora tachada al lado. |
| 29. Llegan láminas cinco minutos antes | Operador, Orador en la sala | Preparar | Pedirlas en PDF. Sumarlas, pasar todas una vez en la vista previa y recién ahí usarlas. Si el PDF no abre, el orador empieza sin láminas y se suman cuando estén. | El orador sale con la versión correcta. | Un orador aparece con un archivo nuevo antes de subir. | «Presentaciones y documentos» y, en la ficha del orador, «Probadas». | La primera lámina tiene el título que dice el orador, y el total coincide. |
| 30. Un orador no llega | Moderador, Productor | Preparar | Adelantar a otro que esté en la sala y probado, o abrir preguntas de la charla anterior. Avisar al público qué cambió. | El programa sigue sin un hueco. | Faltan diez minutos y no contesta. | Las flechas de la agenda para cambiar el orden, o «No se hace». | La página muestra el orden nuevo, y la suspendida aparece tachada. |
| 31. Se corta un orador a distancia | Operador, Moderador, Orador a distancia | Trabajo | Volver a la escena del moderador, que cuenta lo que pasa y toma una pregunta. El orador entra de nuevo con el mismo enlace. Si en dos minutos no vuelve, sigue por teléfono sobre sus láminas. | El público no mira una imagen congelada. | La imagen se congela o se oye entrecortado. | La escena del moderador; después, «Admitir». | El orador se ve y se oye otra vez antes de volver a ponerlo. |
| 32. Se tocó la charla equivocada | Operador | Trabajo | Volver atrás enseguida. Nada de lo cargado se pierde. | La agenda queda como antes. | El nombre en pantalla o el reloj son de otra charla. | «Tocada por error». | El botón principal ofrece otra vez la charla correcta y el nombre en pantalla cambia. |
| 33. No se oye al orador | Operador, Moderador | Oradores | Darle el micrófono de mano del moderador primero y buscar la causa después. El orador repite la última idea: la grabación también la perdió. | Se vuelve a oír en menos de un minuto. | El medidor del micrófono está quieto mientras el orador habla. | El canal de su micrófono en «Sonido». | El medidor se mueve y en el teléfono se oye. |
| 34. Se corta la transmisión | Operador | Salir en vivo | No cortar: el programa vuelve a conectar solo y la grabación sigue en la máquina. La charla sigue para la sala. Revisar el cable. Si pasan unos minutos, usar el internet del teléfono y avisar en la página y en las redes. | La transmisión vuelve al mismo enlace y no se pierde nada de la grabación. | El botón «En vivo» se pone amarillo y dice «Reconectando», o avisan que no se ve. | Nada al principio. Si hay que explicar, la placa «Dificultades técnicas» en «Salir en vivo». | El botón vuelve a rojo y en el teléfono se ve otra vez. |

### Cierre

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 35. Cerrar el día | Moderador, Productor | Trabajo | Agradecer a oradores, intérprete y auspiciantes. Decir a qué hora sigue mañana, dónde van a estar los videos y cómo dejar una opinión. | El público sabe qué viene. | «Terminar la charla» en el cierre. | La agenda ya muestra la primera charla del día siguiente, o que no queda ninguna. |
| 36. Despedir y terminar el vivo del día | Operador | Salir en vivo | Poner la placa de cierre, esperar unos 15 segundos por el atraso y recién ahí terminar. Dejar de grabar al final. Al día siguiente se usa el otro vivo: uno terminado no se vuelve a abrir. | El vivo del día queda cerrado y la grabación, guardada. | «Salir en vivo», «Poner la placa» y después «Terminar». Por último, «Dejar de grabar». | El botón vuelve a decir «Salir en vivo» y en el teléfono la plataforma muestra que terminó. |
| 37. Copiar la grabación | Operador | Terminar | Copiar la grabación del día a otro disco antes de apagar. Si hay un segundo día, mirar que quede lugar. | Dos copias en dos lugares. | La carpeta de grabaciones, en «Grabación y transmisión». | La copia abre y dura lo mismo que el original. |

### Días después

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 38. Revisar lo que quedó publicado | Operador, Productor | Salir en vivo | Abrir el video de cada día: mirar quién lo puede ver, si hay algún aviso por la música de las pausas y si el principio y el final están bien. Recortar la espera en YouTube Studio. | El video de cada día queda publicado como corresponde, o retirado. | El enlace del vivo, en el navegador. Los avisos por música se ven en YouTube Studio. | El enlace se abre desde otra cuenta, o no se abre si tenía que quedar privado. |
| 39. Separar el video de cada charla | Operador | Terminar | El programa ya sabe dónde empezó y terminó cada una. Separarlas, abrir cada archivo y escuchar los primeros y los últimos segundos. La grabación entera no se toca. | Un archivo por charla, con su título y su orador, en la carpeta «Charlas». | «Separar todas». | Cada una dice «Listo» y su archivo empieza donde empieza la charla. |
| 40. Publicar cada video | Productor, Operador | Terminar | Marcar el permiso en la ficha de cada charla: solo esas se suben, de a una, con su título y el nombre del orador. Conviene subirlas para ver solo con el enlace, mirarlas y recién ahí hacerlas públicas en YouTube Studio. Pegar el enlace de cada una: la página lo muestra al lado de la charla. | Quien quería una sola charla la encuentra sin buscar en ocho horas de video. | «Dio permiso para publicar su video» en la charla. Después, «Subir a YouTube las que tienen permiso» y el campo del enlace. | En la página, «Para volver a ver» muestra cada video y se abre. |
| 41. Publicar las presentaciones | Productor, Orador en la sala | Preparar | Publicar solo las que tienen permiso escrito. Las otras no aparecen en la página ni en la lista de documentos. | El material queda junto a su charla. | En la charla, «Dio permiso para publicarla»; el resto, en «Material para el público». | Desde un teléfono se bajan las que tienen permiso y no se ve ninguna otra. |
| 42. Rendirle cuentas al auspiciante | Productor, Auspiciante | Terminar | Guardar la cuenta de veces y minutos, compararla con lo acordado y mandarla con dos capturas. | Cada auspiciante recibe un número, no una impresión. | «Guardar la cuenta para mandársela». | El archivo tiene a todos, con sus veces y su tiempo. |
| 43. Agradecer y dejar listo el próximo | Productor, Moderador | Inicio | Mandar a cada orador el enlace a su video y las preguntas que quedaron sin responder. Anotar qué se atrasó y por qué. El evento guardado sirve de base para el año que viene. | Oradores agradecidos y un próximo evento que no empieza de cero. | «Repetí el último webinar», o tocar el evento guardado. | El evento está en «Tus eventos». |

**Al final queda:** El evento transmitido y grabado, un video por charla, las preguntas respondidas y la cuenta de cada auspiciante.

**Lo que la ventana todavía no hace:**

- **Abrir la inscripción:** El correo de confirmación al inscripto. Hoy la página le dice que ya está en la lista.
- **Cargar a los auspiciantes:** Cargar el logo desde la ventana. Hoy se lo pedís al asistente.
- **Preparar al intérprete:** Un canal de audio por idioma en la página. Hoy la interpretación va en un vivo aparte o en la sala.
- **Elegir y responder preguntas:** Que «Mostrarla» ponga la pregunta en la imagen. Hoy solo la marca; el cartel se lo pedís al asistente.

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

## OurWorship: una celebración, de los días antes al video para las familias

Acompañar la celebración con las letras, las lecturas y las cámaras, sin distraer a nadie ni interrumpir un silencio. [El prompt](../../versiones/iglesias/asistente/es/prompt.md).

- **Voluntario:** Llega veinte minutos antes y maneja solo las letras, las cámaras y la transmisión.
- **Reemplazante:** Viene cuando falta el voluntario, a veces por primera vez. Sigue la lista de «Probar».
- **Quien preside:** Decide el orden, las lecturas y los silencios. Durante la celebración no mira el programa.
- **Quien dirige la música:** Elige los cantos y puede repetir una estrofa sin avisar.
- **Quien lee:** Lee en público. Necesita saber qué lee y cuándo.
- **Secretaría:** Carga los avisos, los horarios y cómo colaborar.
- **La familia:** Pide el enlace de un casamiento, un bautismo o una despedida, y después el video.
- **Quien la sigue desde su casa:** Mira y reza desde el celular o la tele, a veces desde la cama.

### Días antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 1. Empezar o repetir una celebración | Voluntario, Quien preside | Inicio | Elegir una plantilla la primera vez, o repetir la de la semana pasada. Decir cómo le dicen ustedes: misa, culto, reunión, servicio. | Un proyecto con sus cámaras, sus momentos y sus letras. | «Empezar una celebración». Para repetir: «Preparar», «Duplicar» en la de la semana pasada y ponerle la fecha nueva. | Arriba de la pantalla de trabajo se lee el nombre con la fecha de esta semana. |
| 2. Acordar el orden y los silencios | Quien preside, Voluntario | Música | Preguntar qué va primero, dónde hay un silencio y qué parte no se transmite. Cargarlo en ese orden. | El orden de hoy completo, con los silencios marcados. | «Sumar un momento». En los silencios, tildar «Es un momento de silencio». Las flechas cambian el orden. | Leído de arriba abajo con quien preside, no falta nada. |
| 3. Cargar las lecturas y quién lee | Quien preside, Quien lee | Música | Copiar cada texto del libro o la traducción que usan. Escribir la cita y quién lee. Pasarle la lectura a esa persona. | En pantalla sale primero quién lee y después el texto, de a poco. | «Sumar una lectura», pegar el texto y «Guardar». | Quien preside leyó la cita y el comienzo en la pantalla, y son los que eligió. |
| 4. Poner los cantos | Quien dirige la música, Voluntario | Música | Sumar los que ya están guardados. Los nuevos se pegan una sola vez y quedan para todas las semanas. | Las letras cortadas por estrofa, en el orden en que se cantan. | «Sumar a hoy» en un canto guardado, o «Canto nuevo», pegar la letra con un renglón vacío entre estrofas y «Guardar y sumar a hoy». | No aparece ningún «Sin letra cargada», y quien dirige la música leyó la letra: es la versión que cantan ellos. |
| 5. Anotar los permisos de la música | Quien dirige la música, Secretaría | Música | Ver qué cantos tienen dueño y si la comunidad tiene licencia para cantarlos, mostrarlos y transmitirlos: son tres permisos distintos. También una grabación que suena de fondo tiene dueño. | Se sabe antes qué canto puede hacer que la plataforma silencie o corte el video. | «Editar» en el canto y «Permiso para cantarlo y transmitirlo». «Mostrar la letra en la página», solo con permiso. | No queda ningún «Sin permiso anotado», o decidieron juntos qué hacer con ese canto. |
| 6. Conectar el canal de la comunidad | Voluntario, Secretaría | Salir en vivo | Se hace una sola vez, con la cuenta de la comunidad y no con la de una persona. En YouTube hay que pedir antes la habilitación para transmitir en youtube.com/features. | El programa puede armar los vivos en el canal. | «Salir en vivo», «+ YouTube» y «Conectar». También «Conectar» en «El vivo». Se abre el navegador y ahí se acepta. | Al lado de la cuenta se lee el nombre del canal. La primera habilitación de YouTube puede tardar hasta 24 horas: por eso se hace días antes. |
| 7. Armar el vivo de esta semana | Voluntario | Salir en vivo | La primera vez se cargan el nombre, el día y la hora de siempre. Después, cada semana se arma con la fecha que toca. Armarlo no transmite nada. | El vivo existe en el canal con la fecha de esta semana y el enlace se puede mandar. | En «El vivo»: «La de todas las semanas», «Armar el vivo» y «Copiar el enlace». Con «Armarlo solo cada semana» no hace falta volver. Desde «Salir en vivo» se elige otro o se crea uno suelto. | Dice «El vivo está listo» con el día y la hora. En «Salir en vivo» aparece tildado. |
| 8. Un casamiento, un bautismo o una despedida | Voluntario, La familia | El vivo | Hablar con la familia: quién lo puede ver, si queda grabado y cuánto tiempo. Se arma con enlace privado, en YouTube: Facebook no tiene. | Un vivo que no aparece en el canal, y la familia tiene el enlace. | «Una fecha única», el nombre, el día y la hora. En «Quién puede verlo», «Solo con el enlace». «Armar el vivo» y «Copiar el enlace». | El enlace abre en otro celular, y el vivo no se ve entrando al canal. |
| 9. Cargar los avisos y los horarios | Secretaría | El vivo | Poner al día la página que siguen desde su casa: avisos, próximas celebraciones, dirección y cómo colaborar. | Una sola página con el vivo, lo que se canta, los avisos y los horarios. | «Sumar» en cada lista. Al salir de un campo queda guardado. «Copiar el enlace» o «Mostrar el QR» para la cartelera. | «Verla» la abre en el navegador con lo que se cargó. |
| 10. Dejar todo listo para el reemplazante | Voluntario, Reemplazante | Probar | Escribir a quién llamar. Mostrarle una vez dónde se enchufa y por dónde se prende. El resto está en la lista. | Quien venga puede hacerlo sin ayuda. | «Probar», abajo de todo: «A quién llamar». | El reemplazante contó en voz alta la lista, sin preguntar. |

### La hora antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 11. Seguir la lista de antes de empezar | Reemplazante, Voluntario | Probar | Ir de arriba abajo. Lo del círculo lo revisa el programa; lo del cuadrado se tilda a mano. Cada punto dice qué hacer si falla. | No queda nada para adivinar cuando empieza. | «Probar» y cada cuadrado de la lista. | Arriba dice «Está todo. Podés empezar.». |
| 12. Probar el sonido mientras ensaya el coro | Voluntario, Quien dirige la música | Probar | Escuchar a quien preside, a quien lee y al coro, uno por vez. El coro ensayando es la prueba: después no hay otra. | Se entiende lo que se lee y el canto no satura. | En «Sonido», la barra de cada micrófono. Que suba y no llegue al rojo. | Con auriculares se entiende cada palabra. |
| 13. Acomodar las dos cámaras | Voluntario | Probar | Una general, que sirva siempre, y otra más cerca. Preguntar a quién no mostrar. | Dos tomas quietas y una a la que volver cuando hay duda. | Tocar cada escena y mirar «Lo que se ve». | Cada escena muestra la cámara que dice, sin nadie de los que pidieron no salir. |
| 14. Confirmar los cambios de último momento | Quien preside, Voluntario | Música | Preguntarle a quien preside si cambió algo: una lectura, quien lee, un canto menos. | El orden de la pantalla es el que va a pasar. | «Editar» para cambiar, «✕» para quitar, las flechas para mover. | Quien preside lo confirmó. |
| 15. Probar antes de que haya público | Voluntario, Reemplazante | Salir en vivo | Mirar que el vivo sea el de hoy y que haya internet, por cable si se puede. Grabar un minuto del ensayo y escucharlo. | Imagen, sonido y vivo correctos antes de salir. | «Salir en vivo» para ver adónde sale, y «Grabar» para el minuto de prueba. | La grabación se ve y se oye bien, y está tildado solo el vivo de hoy. |
| 16. Empezar la señal con la placa de espera | Voluntario, Reemplazante | Salir en vivo | Diez minutos antes. Quien la sigue desde su casa entra y ve que está en el lugar correcto. Cerrar los micrófonos: la placa tapa la imagen, no el sonido, y se oiría lo que se habla. | El vivo está abierto y muestra «Ya empezamos». | «Salir en vivo», «Empezar con la placa de espera» y «Empezar la señal». | En el celular se ve la placa y no se oye nada. Llega con unos segundos de atraso: es normal. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 17. Empezar de verdad | Voluntario, Reemplazante | Salir en vivo | Cuando quien preside se acerca: cámara general, micrófonos abiertos y sacar la placa. Tiene que quedar grabando. | En las casas se ve y se oye desde la primera palabra. | «Salir en vivo» y «Empezar de verdad». | Arriba, el botón cuenta el tiempo en rojo y el de al lado dice que graba. En el celular, con auriculares, se oye. |
| 18. Pasar las letras | Voluntario, Quien dirige la música | Trabajo | Mostrar la estrofa un instante antes de que se cante. Al terminar el canto, el mismo botón limpia la pantalla: nunca salta solo al canto siguiente. | Todos pueden cantar sin buscar el papel. | «Sigue», que dice qué viene, o la tecla AvPág de un pasador de láminas. | La estrofa que se ve queda marcada en la lista. |
| 19. Acompañar una lectura | Quien lee, Voluntario | Trabajo | Primero sale quién lee y la cita, con la cámara en esa persona. Después el texto, de a unas frases, al ritmo de quien lee. | Se puede leer y escuchar a la vez. | «Sigue», una vez por parte. | El texto en pantalla no se adelanta a la voz. |
| 20. Cuidar un silencio | Voluntario, Reemplazante, Quien preside | Trabajo | Cámara quieta, pantalla limpia y las manos lejos del teclado. El silencio lo termina quien preside, no el programa. | No aparece nada en pantalla y los avisos de la computadora no suenan. | «Silencio». Para terminarlo, el mismo botón. Un silencio marcado en el orden empieza al llegar. | El botón queda lleno y dice «En silencio». Las letras quedan apagadas hasta terminarlo. |
| 21. Cambiar de cámara despacio | Voluntario | Trabajo | Pocas veces y en un cambio de momento. Nunca de cerca a quien llora, a quien reza ni a un chico. | Una transmisión que no distrae. | La escena, abajo del programa. | «Se ve» dice, arriba, la escena que elegiste. |
| 22. Seguirla desde casa | Quien la sigue desde su casa | El vivo | Abrir el enlace, sin instalar nada ni tener cuenta. Agrandar la letra si hace falta y seguir lo que se lee y se canta. | Quien está enfermo o lejos reza a la par. | El enlace que llegó por mensaje, o el QR. | En la página se ve el video y, abajo, el momento en que van. |
| 23. Mirar que siga saliendo | Voluntario | Salir en vivo | Entre un momento y otro, nunca en un silencio: mirar el color del botón de arriba y el celular. | Un problema se ve antes de que llame alguien. | El botón «En vivo», que muestra cómo va cada lugar. | El botón está rojo, no amarillo. |

### Si algo se complica

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué se ve | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|---|
| 24. Repiten una estrofa sin avisar | Voluntario, Quien dirige la música | Trabajo | Volver a ella con un toque y seguir. Si vuelven al estribillo, después el programa sigue en la estrofa que tocaba. Si te perdiste, sacá la letra: es mejor que una equivocada. | La letra vuelve a ir con el canto. | Cantan otra vez lo mismo, o se saltean una estrofa. | «Repetir estrofa», «Estribillo», o la estrofa en la lista. «Quitar la letra» si hay duda. | Lo marcado en la lista es lo que se está cantando. |
| 25. Cambian una lectura o un canto en el momento | Quien preside, Voluntario | Trabajo | No buscar el texto apurado. Dejar la pantalla limpia y la cámara en quien lee: se escucha igual. Después seguir con lo que venga, tocándolo en la lista. | La celebración no espera al programa. | Quien lee empieza con otro texto que el cargado. | «Quitar la letra» y, después, la parte que sigue en la lista. | En pantalla no queda el texto que ya no va. |
| 26. Un silencio que nadie avisó | Reemplazante, Voluntario | Trabajo | Tocar «Silencio» y nada más. No cambiar de cámara ni arreglar otra cosa hasta que vuelvan a hablar. | Nada lo interrumpe. | Todos callan y no sabés por qué. | «Silencio». | El botón dice «En silencio». |
| 27. Se ve pero no se oye | Voluntario, Reemplazante | Probar | Mirar si se mueve la barra del micrófono. Si no se mueve, es el micrófono: pila o cable. Si se mueve, está callado en «Sonido» o el celular está en silencio. | Vuelve el sonido sin cortar el vivo. | Alguien escribe que no escucha. | «Preparar», «Probar» y, en «Sonido», el parlante del micrófono. | En el celular, con auriculares, se entiende. |
| 28. Una cámara se queda sin imagen | Voluntario, Reemplazante | Trabajo | Pasar a la otra y quedarse ahí. Arreglar la que falló en un canto, no en una oración. | La transmisión sigue con una sola cámara. | La imagen queda negra o congelada. | La escena de la otra cámara. Después, el cable y el botón de encendido de la que falló. | En «Lo que se ve» hay imagen. |
| 29. Se corta la transmisión | Voluntario, Reemplazante | Salir en vivo | No cortar ni volver a empezar: el programa se conecta solo y la grabación sigue en la computadora. Revisar el cable. Si pasan unos minutos, usar el internet del celular y avisar por el grupo de la comunidad. | Vuelve en el mismo enlace, y la celebración queda completa en la grabación. | El botón «En vivo» se pone amarillo y dice «Reconectando», o avisan que no se ve. | Nada al principio. Si hay que explicar, la placa «Dificultades técnicas» en «Salir en vivo». | El botón vuelve a rojo y en el celular se ve otra vez. |
| 30. La plataforma silencia o corta por la música | Voluntario, Quien dirige la música | Salir en vivo | El programa no puede saberlo: se ve en YouTube Studio o en el celular. Si silencia un canto, seguir. Si corta el vivo, seguir grabando y subir el video después sin ese canto. No abrir otro vivo con la misma música. | La celebración queda grabada aunque la plataforma la corte. | En el celular no se oye un canto, o dice que el video no está disponible, y acá todo parece normal. | El celular. En YouTube Studio, «Derechos de autor». | Arriba sigue diciendo que graba. |
| 31. Tocaste algo y no sabés qué pasó | Reemplazante | Trabajo | Respirar: nada de lo que hay en esta pantalla borra la celebración. Volver a la cámara general y tocar «Silencio» para limpiar la pantalla. Después, llamar a quien figura en «Probar». | En las casas se ve la imagen general, sin nada raro. | Apareció algo que no esperabas. | La escena general y «Silencio». | En «Lo que se ve» está la cámara general, limpia. |

### El cierre

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 32. Despedir y terminar el vivo | Voluntario, Reemplazante | Salir en vivo | Dejar que termine el último canto. Cerrar los micrófonos antes que nada: la gente se queda conversando. Poner la placa, esperar quince segundos y recién ahí terminar. Parar la grabación al final. | El vivo cerrado, la grabación guardada y ninguna conversación publicada. | «Salir en vivo», «Poner la placa» y después «Terminar». Por último, el botón «Graba», que para la grabación. | El botón vuelve a decir «Salir en vivo» y el celular muestra que terminó. |
| 33. Comprobar la grabación y dejar todo como estaba | Voluntario, Reemplazante | Terminar | Abrir el video y mirar el principio y el final. Dejar pilas cargando, cables en su lugar y una línea para el próximo si algo anduvo mal. | La copia propia está sana antes de apagar. | «Terminar» y, en «Grabación y transmisión», la carpeta de grabaciones. | El video se abre, se oye y dura lo que duró la celebración. |

### Días después

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 34. Revisar lo que quedó publicado | Voluntario, Secretaría | Salir en vivo | Abrir el video en el canal: quién lo puede ver, si hay un aviso por la música y si quedó una conversación al principio o al final. | El video queda como corresponde, o se retira. | El enlace del vivo, en el navegador. Los avisos por música están en YouTube Studio. | El enlace se abre desde otra cuenta. Uno privado no aparece en el canal. |
| 35. Darle el video a la familia | La familia, Voluntario | Terminar | Mandar el enlace a quien lo pidió. Si quieren guardarlo, pasarles el archivo de la grabación. Preguntar si lo dejan publicado y hasta cuándo. | La familia lo tiene, y queda publicado solo lo que ella quiere. | El enlace del vivo o el archivo de la carpeta de grabaciones. | La familia contestó que lo pudo abrir. |
| 36. Sumarla a la página | Secretaría | Terminar | Agregar el video a las celebraciones para volver a ver, sacar los avisos viejos y cargar las próximas fechas. Un casamiento o una despedida no va acá. | Quien no pudo conectarse la encuentra en el mismo enlace de siempre. | En «Página para compartir», «Celebraciones para volver a ver»: ya trae el nombre y el enlace. «Sumar». | En la página aparece con su fecha y se abre. |
| 37. Guardar lo aprendido | Voluntario, Reemplazante, Quien dirige la música | Preparar | Hablar cinco minutos: qué estrofa faltó, dónde hubo un silencio sin marcar, qué costó. Corregirlo ahora, en el proyecto que se va a repetir. | La semana que viene empieza mejor que esta. | «Preparar» y «Duplicar», para la semana que viene. «Editar» en el canto que tenía un error. | El proyecto nuevo ya tiene la fecha y las correcciones. |

**Al final queda:** La celebración transmitida y grabada, con su página para seguirla, y el video en manos de quien no pudo ir.

**Lo que la ventana todavía no hace:**

- **Cargar las lecturas y quién lee:** Las lecturas del día no vienen incluidas: cada comunidad usa su calendario y su traducción. El asistente las busca y dice de dónde salieron.
- **Darle el video a la familia:** Cortar un pedazo, como los votos o el bautismo, desde esta pantalla. Hoy se hace con un programa de edición.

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

## OurMeet: una reunión, de la invitación a quién hace qué

Que los de la mesa y los que están lejos trabajen juntos, que se termine a hora y que nadie se vaya sin saber qué le toca. [El prompt](../../versiones/reuniones/asistente/es/prompt.md).

- **Quien organiza:** Coordina el equipo, convoca, lleva los temas y maneja el programa.
- **Quien toma nota:** Escribe en el momento qué se decidió, quién lo hace y para cuándo. En una reunión chica es la misma persona que organiza.
- **Quien se conecta a distancia:** Entra con el enlace desde su casa, la calle o el auto detenido.
- **Quien viene diez minutos:** Entra para un solo tema y se va.
- **Invitado de afuera:** Un cliente o proveedor. No instala nada y no conoce el programa.
- **Quien necesita leer lo que se dice:** Una persona sorda o en un lugar donde no puede escuchar.
- **Quien no pudo venir:** Quiere saber en dos minutos qué se decidió y qué le toca.

### Días antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 1. Elegir la reunión | Quien organiza | Inicio | Abrir la de la última vez si es la misma reunión, o empezar una con la plantilla que se parece: chica, sala y remotos, directorio o presentar a un cliente. | La reunión abierta, con sus escenas armadas. | La reunión en «Tus reuniones», o una plantilla. | Arriba se lee el nombre de la reunión de hoy, no el de otra. |
| 2. Arrancar con lo que quedó | Quien organiza, Quien toma nota | Terminar | Si la reunión se repite, cerrar la anterior. Las tareas sin hacer pasan solas y lo que quedó sin resolver vuelve como tema. | Nadie tiene que buscar la minuta de la semana pasada. | «Terminar» y «Preparar la próxima». | En «Lo que se acuerda» están las tareas sin hacer, y en «Temas», lo que no se resolvió. |
| 3. Escribir los temas con su tiempo | Quien organiza | Preparar | Un tema por línea, con los minutos y quién lo lleva: «Presupuesto - 10 min - Laura». Primero lo que necesita una decisión. Dejar cinco minutos para el cierre. | La lista ordenada, con su tiempo y su responsable. | El cuadro de «Temas», «Usar estos temas» y las flechas para ordenar. | El total de minutos entra en la hora que pediste. |
| 4. Sumar lo que hay que leer antes | Quien organiza | Preparar | Cargar los números, la propuesta o el contrato. Lo que no tiene que ver todo el que recibe el enlace, no se carga. | Los documentos quedan en la página de la reunión y listos para mostrar. | «Documentos». | El documento se abre y es la última versión. |
| 5. Abrir la entrada desde afuera | Quien organiza | Invitar | Si alguien se conecta desde otro lugar, prender el acceso por internet. Se hace antes de mandar el enlace, porque el enlace cambia. | El enlace anda desde cualquier lugar. | «Que entren desde afuera». | Desaparece el aviso de que anda solo en tu red. Abrilo en un teléfono con los datos móviles, sin el wifi. |
| 6. Mandar un solo enlace | Quien organiza, Invitado de afuera | Invitar | Poner el día y la hora, sumar a cada persona con su correo y mandar la invitación. Ya dice los temas, que no hay que instalar nada y que puede grabarse. | Cada uno tiene en un mensaje cuándo es, por dónde entra y qué se va a tratar. | «Sumar» por cada persona. Después, «Escribir el correo» o «Copiar la invitación». | Mandátela a vos y abrila en el teléfono: tiene que pedir tu nombre y nada más. |
| 7. Mirar los temas y agendar | Quien se conecta a distancia, Quien viene diez minutos, Invitado de afuera | Invitar | Abrir la página de la reunión, leer lo marcado y ver a qué hora es cada tema. El que viene para uno solo ya sabe cuándo entrar. | Llegan sabiendo de qué se habla. | El segundo enlace de la invitación y «Agendar la reunión». | La página muestra la lista de temas con su hora. Si dice «Reunión privada», el enlace se cortó al copiarlo. |
| 8. Preparar los subtítulos | Quien organiza, Quien necesita leer lo que se dice | Trabajo | Si alguien necesita leer, pedirle al asistente que ponga subtítulos y probarlos con el micrófono de la sala. Mandar también los documentos antes. | Lo que se dice aparece escrito en la imagen, para todos. | El cuadro de abajo: «Poné subtítulos de lo que se dice en la sala». | Hablá desde la punta de la mesa: la frase tiene que aparecer completa. Preguntale a quien los usa si el tamaño le sirve. |
| 9. Solo si se transmite: decidirlo y avisar | Quien organiza | Transmitir | Una reunión no sale a internet. Si hace falta (una presentación abierta, un anuncio a toda la empresa), decidir quién la va a ver, avisar a todos los que participan y pedir en la plataforma el servidor y la clave. | Todos aceptaron salir, y el destino está cargado. | «Transmitir», «Salir en vivo» y «+ Otro (servidor y clave)». | El destino aparece en la lista. En la plataforma, el vivo no está en público si no lo decidieron así. |

### Una hora antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 10. Preparar la sala | Quien organiza | Probar | Encender la tele, elegir la cámara y el micrófono de la mesa y sentarse en el lugar más lejano a hablar. Dejar un solo micrófono y un solo parlante abiertos en la sala: dos hacen eco. | Los de afuera ven a toda la mesa y la escuchan. | «Cámaras y fuentes» y «Sonido». | En la imagen entran todas las sillas, y el nivel de sonido se mueve cuando hablás desde la punta. |
| 11. Probar con alguien de afuera | Quien organiza, Quien se conecta a distancia | Invitar | Entrar con el teléfono, o pedirle a uno de los que están lejos que entre cinco minutos antes, y hablar con él. | Se sabe antes de empezar si alguien no escucha. | El enlace de la invitación y «Admitir». | Vos lo escuchás, él te escucha, y no se oye a sí mismo repetido. |
| 12. Dejar listo lo que se va a mostrar | Quien organiza | Reunión | Abrir el documento en la página que hace falta y cerrar en la computadora lo que no tiene que verse. | El documento aparece con un toque. | «PDF» y «Escenas». | Desde la otra punta de la mesa se leen los números. |
| 13. Solo si se transmite: empezar con la placa | Quien organiza | Salir en vivo | Diez minutos antes, empezar la señal con la placa de espera y los micrófonos cerrados. La placa tapa la imagen, no el sonido. | El público ve la placa y nadie escucha la charla previa. | «Empezar con la placa de espera» y «Empezar la señal». | En un teléfono se ve la placa y no se oye nada. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 14. Dejar entrar | Quien organiza, Quien se conecta a distancia, Invitado de afuera | Trabajo | Admitir a los que esperan mirando el nombre. Si hay alguien que no reconocés, preguntar antes. Saludar al de afuera y decirle quiénes están. | Está quien tiene que estar, y nadie más. | «Admitir», en «A distancia». | Los nombres de «A distancia» son los que invitaste. |
| 15. Avisar y grabar | Quien organiza, Quien se conecta a distancia, Invitado de afuera | Trabajo | Preguntar en voz alta si alguien no quiere que se grabe. Recién entonces, grabar. Si alguien no quiere, no se graba: la minuta alcanza. | Todos saben que se graba, los de la sala y los de afuera. | «Grabar». | El botón cuenta el tiempo. El que entró por el enlace ve arriba «Se está grabando». |
| 16. Empezar con el primer tema | Quien organiza | Trabajo | Decir a qué hora se termina y arrancar. | El primer tema queda marcado y corre su tiempo. | «Empezar la reunión». | Arriba de los temas se lee «Termina a las…». |
| 17. Llevar cada tema a tiempo | Quien organiza | Trabajo | Cuando faltan dos minutos, pedir la decisión. Si hace falta más, sumar cinco y decir de qué tema salen. Si no se puede decidir hoy, anotarlo sin resolver. | Los temas importantes no se quedan sin tiempo. | «Siguiente tema» o «+5 min». | La hora de «Termina a las…» sigue siendo la que prometiste. |
| 18. Anotar en el momento | Quien toma nota, Quien organiza | Trabajo | Antes de pasar de tema, leer en voz alta lo acordado: qué, quién y para cuándo. Si nadie dice «yo», todavía no hay acuerdo. | Cada tarea con una persona y una fecha. | «Tarea», «Decisión» o «Sin resolver», el nombre, la fecha y «Anotar». | Ninguna línea dice «falta quién» ni «falta fecha». |
| 19. Dar la palabra a los de lejos | Quien organiza, Quien se conecta a distancia | Reunión | En cada tema, preguntar primero a los que están a distancia: son los que no pueden interrumpir. Si todos quieren hablar, usar la lista. | Los de lejos opinan tanto como los de la mesa. | «Uso de la palabra». El que está lejos levanta la mano en su pantalla. | Al cerrar cada tema habló al menos una persona de afuera. |
| 20. Mostrar de qué se habla | Quien organiza, Quien se conecta a distancia, Quien necesita leer lo que se dice | Trabajo | Pasar al documento cuando se habla de un número y volver a las caras cuando se discute. Decir en voz alta qué se está mostrando. | Todos miran lo mismo. | La escena, en la tira de abajo. | La escena marcada es la que querías, y el de lejos confirma que la lee. |
| 21. Tratar el tema de quien se va | Quien viene diez minutos, Quien organiza | Trabajo | Cuando llega, saltar a su tema, contarle en una frase dónde están y anotar su decisión antes de que se vaya. | Decide en diez minutos y la reunión sigue donde estaba. | «Tratar» en su tema. Al terminar, «Volver» en el que quedó a medias. | Su decisión quedó anotada, y el otro tema retomó con el tiempo que le quedaba. |
| 22. Hablar algo sin el invitado de afuera | Quien organiza | Trabajo | Despedir al cliente antes de hablar de precios o de personas, y dejar de grabar. | Lo reservado queda entre los que corresponden. | El cuadro de abajo: «Sacá de la reunión a» y el nombre. Para cortar la grabación, el mismo botón de «Grabar». | En «A distancia» ya no está su cara, y el botón vuelve a decir «Grabar». |
| 23. Solo si se transmite: empezar de verdad | Quien organiza, Quien se conecta a distancia, Invitado de afuera | Salir en vivo | Decir «estamos saliendo», poner la escena, abrir los micrófonos y sacar la placa. Si aparece algo reservado, volver a poner la placa y cerrar los micrófonos. | Se ve lo que decidieron mostrar. | «Empezar de verdad». Para tapar, «Poner la placa». | Los que entraron por el enlace leen arriba que se transmite en vivo. |

### Imprevistos

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué se ve | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|---|
| 24. Alguien no puede entrar | Quien se conecta a distancia, Invitado de afuera, Quien organiza | Invitar | Pedirle que abra el enlace completo en Chrome, Edge, Firefox o Safari, y no dentro de otra aplicación. Si el enlace no abre nada, mirar si está prendido el acceso desde afuera. Mientras tanto, que llame por teléfono. | Entra, o al menos escucha. | Avisa que el enlace no abre o que le pide un PIN. | «Copiar solo el enlace» para mandárselo otra vez. | Su nombre aparece en «Quién espera». |
| 25. No se escucha a alguien | Quien organiza, Quien se conecta a distancia | Probar | Mirar si su nivel se mueve. Si no se mueve, el problema es su micrófono: que lo prenda en la barra de abajo o dé permiso en el navegador. Si se mueve, está cerrado en «Sonido». | Se lo escucha sin parar la reunión. | Mueve la boca y no se oye. | «Sonido». | Dice una frase y la mesa la repite. |
| 26. Hay eco o un chillido | Quien organiza, Quien se conecta a distancia | Probar | Bajar el parlante de la sala. Si en la mesa hay otra computadora o un teléfono conectado a la reunión, cerrarle el micrófono y el sonido. A los de lejos, pedirles auriculares. | Se escucha una sola vez. | Alguien se escucha a sí mismo. | «Sonido». | El de lejos habla y no se oye repetido. |
| 27. Se corta uno que está lejos | Quien se conecta a distancia, Quien organiza | Trabajo | No cerrar la página: vuelve sola a su lugar. En la calle, apagar la cámara y seguir solo con voz. Si no vuelve, tratar otro tema y dejar el suyo para después. | No se pierde su tema ni su lugar. | Su imagen se congela o desaparece. | Él, el botón de la cámara. Vos, «Tratar» en otro tema. | Vuelve a aparecer en «A distancia». |
| 28. Espera alguien que no invitaste | Quien organiza | Invitar | No admitirlo. Preguntar en la mesa si alguien reenvió el enlace. Si nadie lo conoce, rechazarlo. | Nadie escucha lo que no le toca. | Aparece en la espera un nombre que no está en tu lista. | «Rechazar», en «Quién espera». | No está en «A distancia». |
| 29. Se anotó algo mal | Quien toma nota, Quien organiza | Trabajo | Tocar la línea, corregirla y guardar. Si se borró un acuerdo sin querer, pedirle al asistente que deshaga lo último. | La minuta dice lo que se acordó de verdad. | Alguien dice «eso no fue lo que dijimos». | La línea y «Guardar». | Se lee en voz alta y nadie corrige. |
| 30. Salió en vivo sin querer | Quien organiza | Salir en vivo | Terminar la transmisión enseguida, no solo poner la placa. Después, entrar a la plataforma y borrar o poner en privado lo que quedó. Avisar a los que estaban. | Deja de verse afuera. | Alguien ve la reunión en internet, o arriba dice «En vivo» y nadie lo decidió. | «Terminar». | El enlace del vivo, abierto en otro teléfono, ya no muestra la reunión. |

### Cierre

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 31. Leer lo acordado antes de levantarse | Quien toma nota, Quien organiza, Quien se conecta a distancia | Trabajo | En los últimos cinco minutos, leer cada tarea con su nombre y su fecha. Cada uno dice «sí» o la corrige ahí. | Nadie se va sin saber quién hace qué. | La lista «Lo que se acuerda». | No queda ningún «sin completar» arriba de la lista. |
| 32. Terminar | Quien organiza | Trabajo | Agradecer, cerrar el último tema y terminar. La grabación se corta y se abre la minuta. | La grabación guardada y la minuta a la vista. | «Cerrar el tema» y después «Terminar». | El botón vuelve a decir «Grabar». |
| 33. Mandar la minuta antes de salir de la sala | Quien toma nota, Quien organiza | Terminar | Completar lo que falte y mandarla en caliente: a todos la entera y, a cada uno, lo suyo. | A cada uno le llega lo que le toca, con su fecha. | «Copiar la minuta» o «Escribir el correo». Abajo, «Correo» en cada persona. | No aparece el recuadro «Antes de mandarla, completá…». El correo está en tus enviados. |
| 34. Solo si se transmite: cortar antes de seguir hablando | Quien organiza | Salir en vivo | Despedirse, poner la placa, cerrar los micrófonos, esperar quince segundos y terminar. Recién entonces seguir conversando. | Nadie de afuera escucha lo que se habla después. | «Poner la placa» y «Terminar». | El teléfono muestra que el vivo terminó. |

### Después

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 35. Ponerse al día en dos minutos | Quien no pudo venir | Terminar | Abrir la página de la reunión y tocar su nombre. Ve lo suyo, lo que se decidió y lo que quedó sin resolver. | Sabe qué le toca sin llamar a nadie. | El enlace de la página, en la invitación o en la minuta. | Puede decir su tarea y su fecha. |
| 36. Escuchar solo la parte que hace falta | Quien no pudo venir, Quien organiza | Terminar | Si se grabó, la minuta dice en qué minuto de la grabación se anotó cada cosa. Ir un poco antes de ese minuto. | No hay que mirar una hora de video para entender una decisión. | El minuto entre corchetes, en la minuta. | En ese minuto se está hablando de ese tema. |
| 37. Seguir las tareas | Quien organiza, Quien toma nota | Trabajo | A mitad de semana, abrir la reunión, tildar lo hecho y preguntar por lo que vence. | A la próxima reunión llega solo lo que falta. | El cuadrito de cada tarea. | La página de la reunión muestra tachado lo hecho. |
| 38. Decidir qué se guarda | Quien organiza | Terminar | Acordar quién puede ver la grabación y hasta cuándo se guarda. Una charla con un cliente o de personal no se deja para siempre. | No queda dando vueltas un video que nadie necesita. | La carpeta de grabaciones, en la computadora. | En la carpeta están solo las grabaciones que decidieron guardar. |

**Al final queda:** Una minuta con decisiones, tareas con persona y fecha, y lo que quedó sin resolver, en manos de cada uno. La grabación, solo si todos estuvieron de acuerdo.

**Lo que la ventana todavía no hace:**

- **Mandar un solo enlace:** El programa no manda los correos solo: abre tu programa de correo con el mensaje escrito.
- **Preparar los subtítulos:** Un botón propio para prender y apagar los subtítulos: hoy se piden al asistente.
- **Solo si se transmite: decidirlo y avisar:** Crear el vivo desde acá con la cuenta de YouTube, Twitch o Facebook: esta versión no trae esas cuentas.
- **Mandar la minuta antes de salir de la sala:** El envío automático a cada persona: hoy se abre tu programa de correo con cada mensaje escrito.
- **Escuchar solo la parte que hace falta:** Compartir la grabación desde el programa: hoy el archivo queda en tu computadora y lo compartís vos.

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
