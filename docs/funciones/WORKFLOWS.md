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

## OurCeremony: un acto, del protocolo al recuerdo para cada familia

Que cada nombre salga bien escrito y bien dicho, cada momento en su orden, y que quien mira de lejos no se pierda el suyo. [El prompt](../../versiones/actos/asistente/es/prompt.md).

- **Organización:** Silvia, de la vicedirección, o la secretaría: arma el protocolo y responde por la lista de nombres.
- **Locutor o locutora:** Conduce el acto y lee los nombres.
- **Cabina:** Una o un docente, muchas veces solo: cámaras, nombres en pantalla, grabación y transmisión.
- **Sonido:** Un familiar o un docente: himno, música y micrófonos.
- **Dirección y familias:** Quien decide por la escuela: permisos de imagen, qué se publica y cómo se avisa a las familias.

### Días antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 1. Elegir el acto | Organización | Inicio | Elegir colación, o acto patrio o aniversario, o repetir uno guardado, y decir fecha, hora y lugar. | Un acto nuevo con sus momentos en orden. | La plantilla, en el inicio. Para repetir, el acto de «Tus actos». | En «Trabajo», a la izquierda, se leen los momentos: banderas, himno, palabras, entrega y cierre. |
| 2. Cerrar el orden con la dirección | Organización | El acto | Repasar con la dirección quién habla, en qué orden y con qué cargo. No escribir nombres de alumnos en el título de un momento. | Un solo orden, el mismo para el locutor, la cabina y la dirección. | El «Guion»: se cambian el orden y los minutos de cada momento. | Quien dirige la escuela lee el guion y no cambia nada. |
| 3. Pegar la lista de egresados | Organización | Nombres | Copiar las columnas de la planilla de la secretaría: apellido, nombre, curso, mención y cómo se dice. Se pega una vez para los egresados y otra para las autoridades. | Cada curso con su gente, en el orden en que sube. | «Pegar la lista», «Egresados» o «Autoridades», y «Usar esta lista». | El número al lado de cada curso es igual al de la planilla. |
| 4. Revisar cada nombre | Organización, Dirección y familias | Nombres | Mirar primero los avisos y después leer la lista entera con alguien que conozca a los chicos. El programa propone una tilde, pero decide una persona. Ante la duda, se pregunta a la familia. | Ningún nombre mal escrito al aire. | «Para mirar», el nombre, y «Escribirlo …» o «Está bien escrito». Para leerla en papel: «Opciones», «La lista, como planilla». | «Para mirar» y «Sin revisar» dicen 0. |
| 5. Anotar cómo se dice cada apellido difícil | Locutor o locutora, Organización | Nombres | Preguntarle a cada egresado o a su familia y escribirlo como suena, con la sílaba fuerte en mayúsculas. | El locutor lo lee entre corchetes, al lado del nombre. | El nombre y el campo «Cómo se dice». | El locutor lee en voz alta los marcados y quien los conoce asiente. |
| 6. Anotar quién no tiene permiso de imagen | Dirección y familias, Organización | Nombres | Marcar a quien no autorizó que se lo filme, y elegir el plano general para ese momento. Definir también si los nombres se ven en la página de las familias: de fábrica, no. | La cabina se entera antes de que suba, y en la página no sale su nombre. | El nombre y «Permiso de imagen»: «No». En «Opciones», la escena de quien no tiene permiso y qué nombres se ven. | «Sin permiso de imagen» dice la misma cantidad que las autorizaciones que faltan. |
| 7. Preparar el himno y la música | Sonido | Himno y música | Poner en orden el ingreso, el himno y el cierre. Confirmar qué versión del himno y si es cantada, porque algunas duran el doble. | La música correcta, en el orden del acto. | «Música»: «Sumar» y «▶ Play». | Se escuchó cada tema entero, hasta el final. |
| 8. Preparar las pantallas del salón | Cabina | Pantallas | Elegir qué se ve en cada pantalla y sentarse en la última fila a leer un nombre largo. | Los de atrás también ven. | «Identificar» y «Elegir qué mostrar…». | El nombre más largo de la lista entra entero y se lee desde el fondo. |
| 9. Conectar la cuenta donde se transmite | Cabina | Salir en vivo | Conectar la cuenta de YouTube de la escuela, una sola vez, y pedir la habilitación para transmitir en youtube.com/features. Que sea la de la escuela y no la de un docente. | El programa puede crear vivos en esa cuenta y mandarles la señal. | «Salir en vivo», «+ YouTube» y «Conectar». Se abre el navegador y ahí se acepta. | Al lado de la cuenta se lee el nombre del canal. En YouTube, la primera habilitación puede tardar hasta 24 horas: por eso se hace días antes. |
| 10. Programar el vivo del acto | Cabina, Organización | Salir en vivo | Crear el vivo con el nombre del acto, el día y la hora, en «No listado»: solo entra quien tiene el enlace. Programarlo días antes le da a cada familia un enlace que no cambia. | El vivo existe en la plataforma y el público ya tiene el enlace. | «Salir en vivo», «+ YouTube», «Crear uno nuevo…» y «Crear y asignar». Después, «Copiar enlace». | El vivo aparece en la lista con su título y quién lo ve. El enlace se abre en un teléfono con otra cuenta. |
| 11. Armar la página de las familias | Organización | Pantallas | Generar la página con la invitación, el lugar y qué pasa si llueve. Mostrársela a la dirección antes de mandarla. Se ve mientras el programa está abierto y con el acceso remoto prendido. | Una sola dirección con la hora, el lugar y, el día del acto, el vivo. | «Generar la página web», «Que entren desde afuera» y «Abrir». El lugar y qué pasa si llueve se los dictás al asistente. | Se abre en un teléfono sin wifi de la escuela. Sin el enlace completo no se ven ni el video ni los nombres. |
| 12. Mandar el enlace a las familias | Dirección y familias | Salir en vivo | Mandar por el canal de siempre de la escuela el enlace del vivo, la hora con el huso, y a quién avisarle si no anda. Pedir que no lo publiquen en redes. | Quien está lejos sabe dónde y a qué hora entrar. | «Salir en vivo» y «Copiar enlace». | Una familia de afuera confirma que lo abrió y vio la fecha. |
| 13. Ensayar la entrega | Locutor o locutora, Cabina, Sonido | Trabajo | Recorrer el acto con el locutor y nombrar a los diez primeros, sin salir al aire. Probar un ausente y uno que llega tarde. | El locutor y la cabina van al mismo ritmo. | La llave «Ensayo», «Empezar la entrega» y el botón grande de abajo, que dice a quién nombra. | Al apagar «Ensayo», la cuenta vuelve a 0. |

### Una hora antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 14. Poner al día la lista de la mañana | Organización | Nombres | Pegar la planilla nueva encima. Lo que ya se revisó y cómo se dice cada nombre no se pierde. | La lista de hoy, con lo que se anotó en los días anteriores. | «Pegar la lista», «Ver qué cambia» y, si está bien, «Usar esta lista». | «Se suman», «Ya no están» y «Se escriben distinto» dicen lo que avisó la secretaría, y nada más. |
| 15. Probar el sonido en el salón | Sonido | Himno y música | Probar el himno desde el fondo del salón, y el micrófono del locutor y el del estrado con alguien hablando bajo. | El himno se oye parejo y las palabras se entienden. | «▶ Play» en «Música» y los niveles en «Sonido». | Quien está en la última fila levanta la mano, y ningún nivel llega al rojo. |
| 16. Darle los nombres al locutor | Locutor o locutora, Cabina | Trabajo | Cuando el locutor termina de repasar la apertura, probar que el teleprompter muestre a quien empieza, quién sigue y cómo se dice. Llevar igual la lista impresa, por si se apaga. | El locutor lee lo mismo que va a salir en pantalla. | «Pasarle los nombres al locutor», a la derecha. Para la apertura, el guion vuelve a poner sus palabras. | El primer nombre del teleprompter es el que dice «Empieza por». |
| 17. Acordar los lugares con quien saca fotos | Organización, Cabina | Trabajo | Marcar dónde se para sin tapar la cámara, y pasarle quiénes no tienen permiso de imagen. | La cámara y las fotos no se estorban. | Nada: se mira el plano en «Lo que se ve». | Con alguien parado en la marca, la tarima se ve entera. |
| 18. Probar antes de que haya público | Cabina | Salir en vivo | Revisar que el vivo elegido sea el de hoy, que haya internet por cable si se puede, y que se vea y se oiga lo que va a salir. Grabar un minuto y escucharlo. | Imagen, sonido y destino correctos antes de salir. | «Salir en vivo» para ver los destinos, y «Grabar» para el minuto de prueba. | La grabación se ve y se oye bien, y en la lista está tildado solo el vivo de hoy. |
| 19. Empezar la señal con la placa de espera | Cabina | Salir en vivo | Entre 10 y 15 minutos antes, empezar a transmitir con la placa puesta. El público entra y ve que está en el lugar correcto. Los micrófonos quedan cerrados: la placa tapa la imagen, no el sonido. | El vivo está abierto en la plataforma y muestra la placa. | «Salir en vivo», «Empezar con la placa de espera» y «Empezar la señal». | Cada destino dice «en vivo» y «recibe la señal». En el teléfono se ve la placa: llega con unos segundos de atraso, es normal. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 20. Empezar de verdad | Cabina | Salir en vivo | Cuando el locutor hace la seña, poner la escena del escenario, abrir los micrófonos y sacar la placa. Antes del ingreso de las banderas, no después. Grabar también, que es la copia de la escuela. | El público ve y oye lo que pasa, y queda grabado. | «Salir en vivo» y «Empezar de verdad». | El botón de arriba cuenta el tiempo en rojo y dice que graba. En el teléfono, con auriculares, se ve y se oye. |
| 21. Banderas e himno | Cabina, Sonido | Trabajo | Una cámara quieta, sin nombres en pantalla y sin cortes hasta que termina el himno y salen los aplausos. | El momento más formal, sin interrupciones. | «Empezar el acto» y «▶ Play» en la música. Después, nada. | En «El acto» está marcado el himno, y en el teléfono se oye. |
| 22. Presentar a las autoridades | Cabina, Locutor o locutora | Trabajo | Mostrar nombre y cargo cuando cada autoridad empieza a hablar, en el orden que dio la dirección. | Cada persona, con su nombre y su cargo bien puestos. | A la derecha, en «Autoridades»: «Mostrar» y, a los pocos segundos, «Sacar». | En la pantalla del salón se lee el cargo, no el grupo. |
| 23. Empezar la entrega | Cabina, Locutor o locutora | Trabajo | Cuando el locutor la anuncia y la primera persona está al pie de la tarima, nombrarla. | Sale el primer nombre y las familias ven cuánto falta para el suyo. | «Siguiente momento» hasta la entrega y, a la derecha, «Empezar la entrega». | El botón grande de abajo pasa a decir «Nombrar a …» con quien sigue. |
| 24. Nombrar a cada egresado | Cabina, Locutor o locutora | Trabajo | Tocar cuando el locutor empieza a decir el nombre. Antes de tocar, mirar que quien está al pie sea quien dice «Sigue». | Un toque cambia el nombre en pantalla, el teleprompter y la página, y anota el minuto. | El botón grande «Nombrar a …», o la barra espaciadora. | «En pantalla» es quien está en la tarima, y la cuenta sube de a uno. |
| 25. Cuidar a quien no tiene permiso de imagen | Cabina | Trabajo | Pasar al plano general antes de que suba y volver con quien sigue. El locutor lo nombra igual. | Recibe su diploma como todos, sin un primer plano. | Si se eligieron las escenas en «Opciones», nada: cambian solas. Si no, la escena del plano general. | Bajo su nombre dice «Sin permiso de imagen» y «Lo que se ve» muestra el plano general. |
| 26. Mirar que siga saliendo | Cabina | Salir en vivo | Cada tanto, mirar el estado de los destinos y el teléfono. Una sola persona mira el chat de la plataforma. | Un problema se ve antes de que lo avise el público. | El botón «En vivo», que muestra cada destino. | El botón está rojo, no amarillo, y cada destino dice «en vivo». |
| 27. Acompañar a quien mira de lejos | Organización | Trabajo | Tener abierta la página en un teléfono, como la ve un abuelo en otro país: elige el nombre, ve cuántos faltan y puede pedir un aviso con sonido. | Nadie se pierde el momento por no saber cuándo es. | En el teléfono: «¿A quién venís a ver?» y «Avisarme con un sonido». | La cuenta del teléfono baja con cada nombre. El video llega unos segundos después. |
| 28. Terminar la entrega | Cabina, Locutor o locutora | Trabajo | Preguntar en voz baja si llegó alguien que faltaba. Después, sacar el último nombre y seguir con las palabras y la foto de todos. | Nadie presente se queda sin que lo nombren. | «Llegó: es quien sigue», si hace falta, y «Terminar la entrega». | La cuenta llegó al total menos los que figuran en «No estaban», y no hay ningún nombre en pantalla. |

### Imprevistos

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué se ve | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|---|
| 29. Llueve o se pasa de día | Organización, Cabina | Pantallas | Decidir con la dirección y avisar a las familias por el canal de siempre. Si solo cambia el lugar, el enlace sirve igual. Si cambia el día, corregir la fecha del vivo en YouTube Studio: el enlace se conserva. | Todos saben el cambio, con el mismo enlace. | El pronóstico cambió, o la dirección decide hacerlo adentro u otro día. | En «Página de las familias», «Un aviso arriba de la página»: escribirlo y «Publicar». | En el teléfono, el aviso se lee arriba de todo y el vivo muestra la fecha nueva. |
| 30. El acto empieza más tarde | Organización, Cabina | Pantallas | Dejar la placa y los micrófonos cerrados, y decir la hora nueva. | Quien mira de lejos sabe que no se perdió nada. | Es la hora y faltan las autoridades o las familias siguen entrando. | En «Página de las familias», «Un aviso arriba de la página» y «Publicar». No tocar «Terminar». | El vivo sigue con la placa y el aviso se lee en el teléfono. |
| 31. Un nombre salió mal escrito | Cabina, Organización | Trabajo | Corregirlo ya, sin esperar: si está en pantalla, cambia en el acto. Que el locutor lo repita bien y pedir disculpas a la familia después. | Queda bien en la pantalla, la página y el minuto de la grabación. | Alguien avisa, o se ve en la pantalla. | «Corregir este nombre», escribirlo bien y ENTER. Si ya pasó, en la lista de «Nombres». | Se lee corregido en la pantalla del salón. |
| 32. Alguien no vino | Cabina | Trabajo | Saltearlo antes de nombrarlo. No se borra: puede llegar. | Sigue la persona de después, sin un silencio en la sala. | El docente del curso hace la seña, o no hay nadie al pie de la tarima. | «No vino: saltear a quien sigue». | Está en «No estaban» y «Sigue» muestra a otra persona. |
| 33. Llegó alguien que se había salteado | Cabina, Locutor o locutora | Trabajo | Preguntarle si sube ahora o al final, y avisar al locutor con un gesto. | Tiene su momento igual que los demás. | Aparece corriendo mientras se nombra a otro curso. | En «No estaban»: «Llegó: es quien sigue» o «Al final». | Su nombre aparece en «Sigue», o el último en «Después». |
| 34. Se tocó de más | Cabina | Trabajo | Volver uno. El minuto anotado también se corrige. | Vuelve a verse quien está en la tarima. | En pantalla está el nombre de quien todavía no subió. | «Anterior». | «En pantalla» y la tarima coinciden. |
| 35. Cambia el orden a último momento | Organización, Cabina | Nombres | Moverlo en la lista. Para sumar a alguien, dictárselo al asistente con el lugar: «sumá a … después de …». | El orden nuevo, igual para la pantalla, el locutor y la página. | Dos hermanos suben juntos, un curso pasa antes o falta alguien en la lista. | El nombre y «↑ Antes» o «↓ Después». Si fue un error, «Deshacer». | «Sigue» y «Después» muestran el orden nuevo. |
| 36. El himno no suena | Sonido, Locutor o locutora | Himno y música | El locutor invita a cantarlo a capela y la cabina no lo interrumpe si después arranca la pista. | El himno se canta entero. | Pasan tres segundos y la sala está en silencio. | «▶ Play» una sola vez más y mirar el nivel en «Sonido». Si ya cantan, «⏹ Parar». | La sala canta y no hay dos músicas a la vez. |
| 37. Se corta la transmisión | Cabina | Salir en vivo | No cortar ni parar el acto: el programa vuelve a conectar solo y la grabación sigue en la máquina. Revisar el cable y el internet. Si pasan más de unos minutos, usar el internet del teléfono y avisar a las familias que la grabación va a estar completa. | La transmisión vuelve al mismo enlace y no se pierde nada de la grabación. | El botón «En vivo» se pone amarillo y dice «Reconectando», o avisan que no se ve. | Nada al principio. Si hay que explicar, la placa «Dificultades técnicas» en «Salir en vivo». | El botón vuelve a rojo y en el teléfono se ve otra vez. |
| 38. Pasa algo que no hay que mostrar | Cabina | Trabajo | Pasar al plano general o a la placa, y seguir grabando. Cerrar los micrófonos de la tarima si hace falta. | Se cuida a la persona y el acto puede seguir. | Alguien se descompone, se cae o llora y no quiere que lo filmen. | La escena del plano general, o «Salir en vivo» y «Poner la placa». | En el teléfono ya no se ve, unos segundos después. |

### Cierre

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 39. Despedir y poner la música de cierre | Locutor o locutora, Sonido | Trabajo | Agradecer, avisar cómo van a recibir el video las familias y poner la música. | El acto termina con una imagen linda, no con un corte. | «Siguiente momento» hasta el cierre. | El último momento de la lista está marcado. |
| 40. Despedir y terminar el vivo | Cabina | Salir en vivo | Poner la placa de cierre, esperar unos 15 segundos por el atraso y recién ahí terminar. Parar la grabación al final. | El vivo queda cerrado en la plataforma y la grabación, guardada. | «Salir en vivo», «Poner la placa» y después «Terminar». Por último, el botón «Graba», que para la grabación. | El botón vuelve a decir «Salir en vivo» y en el teléfono la plataforma muestra que terminó. |
| 41. Guardar una copia de la grabación | Cabina | Terminar | Abrir la grabación, mirar el principio y el final, y copiarla en otro disco antes de apagar. | La escuela tiene su copia, aunque el video se baje de internet. | «Grabación y transmisión». | El archivo copiado se abre en otra computadora y tiene sonido. |

### Después

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 42. Revisar lo que quedó publicado | Cabina, Dirección y familias | Salir en vivo | Abrir el video en YouTube: mirar que siga no listado, si hay algún aviso por la grabación del himno o la música, y que estén el principio y el final. La dirección da el visto bueno antes de mandarlo. | El video queda publicado como corresponde, o retirado. | El enlace del vivo, en el navegador. Los avisos por música se ven en YouTube Studio. | El enlace se abre desde otra cuenta, o no se abre si tenía que quedar privado. |
| 43. Sacar el minuto de cada egresado | Organización | Nombres | Pegar el enlace del video publicado y guardar la planilla: trae, por persona, el enlace que abre el video justo antes de su nombre. Si están todos corridos, decirle al asistente en qué minuto aparece uno. | Un enlace para cada familia, sin cortar el video a mano. | «Opciones», «Enlace del video publicado» y «El minuto de cada uno». | Se abren el primero, uno del medio y el último, y cada uno empieza con su nombre. |
| 44. Separar el video de cada egresado | Cabina | Terminar | Con la grabación ya cerrada, separar un archivo por persona: desde un momento antes de su nombre hasta quien sigue. La grabación original no se toca. A quien no tiene permiso de imagen no se lo separa. | Un video corto por familia, en una carpeta al lado de la grabación. | «Separar un video por egresado». | Todos dicen «Listo». Se abren tres al azar y en cada uno está la persona del nombre. |
| 45. Mandar a cada familia su momento | Dirección y familias | Nombres | Mandar a cada familia solo su enlace o su video, por el canal de la escuela. No mandar la planilla entera: tiene los nombres de todos. | Cada familia guarda su momento y el abuelo lo ve cuando quiere. | La planilla guardada, en la carpeta del evento, y los videos separados. | Una familia confirma que se abrió en el nombre correcto. |
| 46. Guardar solo lo que hace falta | Dirección y familias, Organización | Nombres | Acordar hasta cuándo queda el video en internet y sacar los nombres de la página cuando las familias ya lo vieron. | Los datos de los menores no quedan dando vueltas. | «Opciones»: en «Qué nombres se ven», «Ninguno». | La página se abre y no muestra ningún nombre. |

**Al final queda:** El acto transmitido y grabado, y para cada familia, el minuto y el video de su egresado.

**Lo que la ventana todavía no hace:**

- **Llueve o se pasa de día:** Cambiar la fecha del vivo desde el programa.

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
- **Recepción:** Está en la puerta: busca a cada uno en la lista y anota al que llega sin inscribirse.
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
| 16. Recibir a la gente | Recepción, Público | Recibir | Abrir la puerta con tiempo. Escribir las primeras letras del nombre y marcar que entró: con acentos o sin ellos, lo encuentra. Al que no está en la lista, anotarlo si queda lugar. | Se sabe cuántos hay en la sala y quién faltó. | «Entró» o, si no está, «Anotar y que pase». Si se marcó a otra persona, «Todavía no». | Arriba, el número de adentro sube con cada uno. |
| 17. Probar antes de que haya público | Operador | Salir en vivo | Revisar que el vivo elegido sea el de hoy y no el de ayer, que haya internet por cable y espacio en el disco para todo el día. Grabar un minuto con láminas y un micrófono abierto, y escucharlo. | Imagen, sonido y destino correctos antes de salir. | «Salir en vivo» para ver los destinos, y «Grabar» para el minuto de prueba. | La grabación se ve y se oye bien, y en la lista está tildado solo el vivo de hoy. |
| 18. Empezar la señal con la placa de espera | Operador | Salir en vivo | Quince minutos antes de la apertura, empezar a transmitir con la placa puesta y «Grabar también» tildado: de esa grabación sale después el video de cada charla. Los micrófonos quedan cerrados, porque la placa tapa la imagen y no el sonido. | El vivo está abierto y muestra la placa. | «Salir en vivo», «Empezar con la placa de espera», «Grabar también» y «Empezar la señal». | Cada destino dice «en vivo» y «recibe la señal». En el teléfono se ve la placa: llega con unos segundos de atraso, es normal. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 19. Empezar de verdad | Operador, Moderador | Salir en vivo | Con el moderador en su lugar, poner la escena del orador, abrir los micrófonos y sacar la placa. Recién ahí el moderador saluda. | El público ve y oye la apertura, y queda grabada. | «Salir en vivo» y «Empezar de verdad». | El botón de arriba cuenta el tiempo en rojo y dice que graba. En el teléfono, con auriculares, se ve y se oye. |
| 20. Empezar cada charla | Operador, Moderador | Trabajo | Cuando el moderador termina de presentar, empezar la charla. Arranca el reloj del orador, sale su nombre en pantalla y la página dice que habla. Con dos salas a la vez, elegir arriba de la agenda la que se transmite. | El reloj, el nombre y la página siguen a la misma charla. | «Empezar la charla que sigue». | La agenda muestra «Le quedan» y el nombre en pantalla es el correcto. |
| 21. Llevar la charla | Orador en la sala, Orador a distancia, Operador | Trabajo | El orador habla mirando el reloj. El operador pasa las láminas y alterna entre el orador, las láminas y los dos juntos. Quien está a distancia comparte su pantalla o pide que le pasen las láminas. | Se ve lo que el orador está contando. | «Siguiente» en «Láminas» y las escenas de abajo. | La lámina en pantalla es la que nombra el orador. |
| 22. Cuidar el tiempo | Moderador, Orador en la sala | Trabajo | A los cinco minutos del final el reloj se pone amarillo, y rojo si se pasa. El moderador se para donde el orador lo vea. Si la charla lo vale, darle cinco minutos: la agenda corre lo que sigue y la página lo avisa. | Cada charla termina a horario, o todos saben cuánto se corrió. | «+5 min», o nada. | Las horas de lo que sigue se corrigen solas y la anterior queda tachada. |
| 23. Decirle algo al orador sin interrumpirlo | Moderador, Operador, Orador en la sala | Trabajo | Mandarle un mensaje corto a su reloj: que se acerque al micrófono, que hable más despacio o que pase a las preguntas. Nada que dé vergüenza: el reloj lo lee cualquiera que lo tenga abierto. | El orador se entera y el público no. | «Mensaje en su reloj» y uno de los mensajes, o escribir otro. Para borrarlo, «Sacarlo». | El botón dice «En su reloj:» y el mensaje. Al terminar la charla se borra solo. |
| 24. Preguntar desde la sala o desde casa | Público | Preguntas | Abrir la página en el teléfono, escribir la pregunta y votar las de otros. No hace falta cuenta ni instalar nada. | La pregunta le llega al moderador. | En la página, «Hacer una pregunta». | La pregunta aparece en la lista de «Preguntas del público». |
| 25. Elegir y responder preguntas | Moderador, Operador | Preguntas | Juntar las repetidas, descartar los insultos y elegir tres. Leerlas en voz alta: en la sala no todos ven la pantalla. Empezar por una de quien mira desde su casa. | Preguntas de la sala y de afuera, sin repetir. | «Mostrarla» y, contestada, «Respondida». | La pregunta se lee en la imagen. Si arriba de la lista dice en qué escena está, poner esa escena. Las contestadas salen de la lista. |
| 26. Terminar la charla | Operador, Moderador | Trabajo | Con el aplauso, terminar la charla. Queda anotado dónde está en la grabación. Si todavía le queda tiempo, el programa pregunta antes. | La agenda pasa a lo que sigue y el video de la charla ya tiene principio y final. | «Terminar la charla». | La charla queda apagada en la agenda y el botón ofrece la que sigue. |
| 27. Mostrar a los auspiciantes y contarlos | Operador, Auspiciante | Terminar | Poner la escena de auspiciantes en las pausas y entre charlas. Tocar cuando cada logo entra y cuando sale: el programa no lo reconoce solo. | La cuenta de veces y minutos de cada uno. | «Entró en pantalla» y, al sacarlo, «Se está viendo». | El tiempo de ese auspiciante corre mientras el botón está rojo. |
| 28. Hacer una pausa sin cortar el vivo | Operador, Moderador | Salir en vivo | El moderador dice a qué hora se vuelve. Al empezar la pausa en la agenda, la placa sale sola con la hora de volver; cerrar los micrófonos, porque la placa no tapa el sonido. La transmisión y la grabación siguen. Al empezar la charla siguiente, la placa se va sola. | Quien mira de lejos sabe que es una pausa y cuándo se vuelve. | «Empezar la pausa». Para otro texto, «En vivo» y «Poner la placa». | En el teléfono se ve la placa y no se oye la sala. La página muestra la hora de la próxima charla. |
| 29. Mirar que siga saliendo | Operador | Salir en vivo | En cada cambio de charla, mirar el estado de los destinos y el teléfono con auriculares. Una sola persona mira el chat de YouTube y le pasa las preguntas al moderador. | Un problema se ve antes de que lo avise el público. | El botón «En vivo», que muestra cada destino. | El botón está rojo, no amarillo, y cada destino dice «en vivo». |

### Imprevistos

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué se ve | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|---|
| 30. Todo viene atrasado | Moderador, Operador, Productor | Trabajo | Mirar qué absorben las pausas. Si no alcanza, sacar minutos de las preguntas de las charlas que vienen, nunca de la exposición, y avisarles a esos oradores. Lo último es suspender una charla, y lo decide el productor. | El día termina a horario o con un atraso conocido. | Arriba de la agenda dice «min tarde» y las horas de lo que sigue salen en amarillo. | «Recuperar con las preguntas». Para suspender una, «No se hace» en su ficha. | La última charla del día vuelve a su hora, sin una hora tachada al lado. |
| 31. Llegan láminas cinco minutos antes | Operador, Orador en la sala | Preparar | Pedirlas en PDF. Sumarlas, pasar todas una vez en la vista previa y recién ahí usarlas. Si el PDF no abre, el orador empieza sin láminas y se suman cuando estén. | El orador sale con la versión correcta. | Un orador aparece con un archivo nuevo antes de subir. | «Presentaciones y documentos» y, en la ficha del orador, «Probadas». | La primera lámina tiene el título que dice el orador, y el total coincide. |
| 32. Un orador no llega | Moderador, Productor | Preparar | Adelantar a otro que esté en la sala y probado, o abrir preguntas de la charla anterior. Avisar al público qué cambió. | El programa sigue sin un hueco. | Faltan diez minutos y no contesta. | Las flechas de la agenda para cambiar el orden, o «No se hace». | La página muestra el orden nuevo, y la suspendida aparece tachada. |
| 33. Se corta un orador a distancia | Operador, Moderador, Orador a distancia | Trabajo | Volver a la escena del moderador, que cuenta lo que pasa y toma una pregunta. El orador entra de nuevo con el mismo enlace. Si en dos minutos no vuelve, sigue por teléfono sobre sus láminas. | El público no mira una imagen congelada. | La imagen se congela o se oye entrecortado. | La escena del moderador; después, «Admitir». | El orador se ve y se oye otra vez antes de volver a ponerlo. |
| 34. Se tocó la charla equivocada | Operador | Trabajo | Volver atrás enseguida. Nada de lo cargado se pierde. | La agenda queda como antes. | El nombre en pantalla o el reloj son de otra charla. | «Tocada por error». | El botón principal ofrece otra vez la charla correcta y el nombre en pantalla cambia. |
| 35. Se llenó la sala | Recepción, Productor, Moderador | Recibir | No dejar pasar a nadie más: es por seguridad. Ofrecer verlo en otra sala con una pantalla o desde el teléfono, con la dirección de la página. Las preguntas se mandan igual desde ahí. | Nadie se queda sin verlo y la sala sigue segura. | El número de adentro llega a la capacidad de la sala y sigue llegando gente. | En «Difundir», apagar «Recibir inscripciones en la página». | La página ya no ofrece inscribirse y el vivo se ve en el teléfono de quien quedó afuera. |
| 36. No se oye al orador | Operador, Moderador | Oradores | Darle el micrófono de mano del moderador primero y buscar la causa después. El orador repite la última idea: la grabación también la perdió. | Se vuelve a oír en menos de un minuto. | El medidor del micrófono está quieto mientras el orador habla. | El canal de su micrófono en «Sonido». | El medidor se mueve y en el teléfono se oye. |
| 37. Se corta la transmisión | Operador | Salir en vivo | No cortar: el programa vuelve a conectar solo y la grabación sigue en la máquina. La charla sigue para la sala. Revisar el cable. Si pasan unos minutos, usar el internet del teléfono y avisar en la página y en las redes. | La transmisión vuelve al mismo enlace y no se pierde nada de la grabación. | El botón «En vivo» se pone amarillo y dice «Reconectando», o avisan que no se ve. | Nada al principio. Si hay que explicar, la placa «Dificultades técnicas» en «Salir en vivo». | El botón vuelve a rojo y en el teléfono se ve otra vez. |

### Cierre

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 38. Cerrar el día | Moderador, Productor | Trabajo | Agradecer a oradores, intérprete y auspiciantes. Decir a qué hora sigue mañana, dónde van a estar los videos y cómo dejar una opinión. | El público sabe qué viene. | «Terminar la charla» en el cierre. | La agenda ya muestra la primera charla del día siguiente, o que no queda ninguna. |
| 39. Despedir y terminar el vivo del día | Operador | Salir en vivo | Poner la placa de cierre, esperar unos 15 segundos por el atraso y recién ahí terminar. Dejar de grabar al final. Al día siguiente se usa el otro vivo: uno terminado no se vuelve a abrir. | El vivo del día queda cerrado y la grabación, guardada. | «Salir en vivo», «Poner la placa» y después «Terminar». Por último, «Dejar de grabar». | El botón vuelve a decir «Salir en vivo» y en el teléfono la plataforma muestra que terminó. |
| 40. Copiar la grabación | Operador | Terminar | Copiar la grabación del día a otro disco antes de apagar. Si hay un segundo día, mirar que quede lugar. | Dos copias en dos lugares. | La carpeta de grabaciones, en «Grabación y transmisión». | La copia abre y dura lo mismo que el original. |
| 41. Dejar listo el día siguiente | Operador, Productor | Salir en vivo | Si el congreso sigue, con la grabación ya copiada: elegir el vivo de mañana y destildar el de hoy, mirar qué oradores de mañana no están probados y pedirles las láminas que faltan esta misma noche. | Mañana se abre y se empieza. | «Salir en vivo» para el destino y «Oradores» para la lista. | En la lista de destinos está tildado solo el vivo de mañana. |

### Días después

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 42. Revisar lo que quedó publicado | Operador, Productor | Salir en vivo | Abrir el video de cada día: mirar quién lo puede ver, si hay algún aviso por la música de las pausas y si el principio y el final están bien. Recortar la espera en YouTube Studio. | El video de cada día queda publicado como corresponde, o retirado. | El enlace del vivo, en el navegador. Los avisos por música se ven en YouTube Studio. | El enlace se abre desde otra cuenta, o no se abre si tenía que quedar privado. |
| 43. Separar el video de cada charla | Operador | Terminar | El programa ya sabe dónde empezó y terminó cada una. Separarlas, abrir cada archivo y escuchar los primeros y los últimos segundos. La grabación entera no se toca. | Un archivo por charla, con su título y su orador, en la carpeta «Charlas». | «Separar todas». | Cada una dice «Listo» y su archivo empieza donde empieza la charla. |
| 44. Publicar cada video | Productor, Operador | Terminar | Marcar el permiso en la ficha de cada charla: solo esas se suben, de a una, con su título y el nombre del orador. Conviene subirlas para ver solo con el enlace, mirarlas y recién ahí hacerlas públicas en YouTube Studio. Pegar el enlace de cada una: la página lo muestra al lado de la charla. | Quien quería una sola charla la encuentra sin buscar en ocho horas de video. | «Dio permiso para publicar su video» en la charla. Después, «Subir a YouTube las que tienen permiso» y el campo del enlace. | En la página, «Para volver a ver» muestra cada video y se abre. |
| 45. Publicar las presentaciones | Productor, Orador en la sala | Preparar | Publicar solo las que tienen permiso escrito. Las otras no aparecen en la página ni en la lista de documentos. | El material queda junto a su charla. | En la charla, «Dio permiso para publicarla»; lo demás, en «Presentaciones y documentos». | Desde un teléfono se bajan las que tienen permiso y no se ve ninguna otra. |
| 46. Rendirle cuentas al auspiciante | Productor, Auspiciante | Terminar | Guardar la cuenta de veces y minutos, compararla con lo acordado y mandarla con dos capturas. | Cada auspiciante recibe un número, no una impresión. | «Guardar la cuenta para mandársela». | El archivo tiene a todos, con sus veces y su tiempo. |
| 47. Agradecer y dejar listo el próximo | Productor, Moderador | Inicio | Mandar a cada orador el enlace a su video y las preguntas que quedaron sin responder. Anotar qué se atrasó y por qué. El evento guardado sirve de base para el año que viene. | Oradores agradecidos y un próximo evento que no empieza de cero. | «Repetí el último webinar», o tocar el evento guardado. | El evento está en «Tus eventos». |

**Al final queda:** El evento transmitido y grabado, un video por charla, las preguntas respondidas y la cuenta de cada auspiciante.

**Lo que la ventana todavía no hace:**

- **Abrir la inscripción:** El correo de confirmación al inscripto. Hoy la página le dice que ya está en la lista.
- **Cargar a los auspiciantes:** Cargar el logo desde la ventana. Hoy se lo pedís al asistente.
- **Preparar al intérprete:** Un canal de audio por idioma en la página. Hoy la interpretación va en un vivo aparte o en la sala.
- **Recibir a la gente:** Marcar a la gente desde un teléfono en la puerta. Hoy se hace en la computadora del programa.

## OurShow: una noche en vivo, de la idea a los recortes

Salir a la vez en Twitch y YouTube con buena imagen y buen sonido, y terminar la noche con los recortes hechos. [El prompt](../../versiones/creadores/asistente/es/prompt.md).

- **Conductor:** Es la cara del programa y casi siempre lo maneja solo, desde la misma computadora donde juega.
- **Moderador:** Si hay: cuida los chats y avisa si algo no se ve o no se oye.
- **Invitado:** Entra con su enlace, desde el navegador del teléfono o de la computadora.
- **Editor:** Elige los recortes y los deja listos para las redes. A veces es el mismo conductor.
- **Marca:** Paga una mención: aprueba el texto y espera la prueba de que salió.

### Días antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 1. Elegir el programa | Conductor | Inicio | Elegir juego, podcast o charla con el chat. Desde la segunda noche, repetir el último: queda todo como estaba. | Un programa con sus escenas: espera, juego o charla, invitado, pausa y cierre. | «Empezar el programa» con la plantilla elegida, o el programa anterior en «Tus programas». | Arriba se lee el nombre del programa y abajo están las escenas. |
| 2. Conectar cámara, juego y micrófono | Conductor | Preparar | Sumar la cámara, el juego y el micrófono, y acomodarlos en su escena. Si se captura la pantalla entera, cerrar mensajes, correo y claves: se ve todo. | Cada escena muestra lo que tiene que mostrar. | «Cámaras y fuentes» y «+». | Al tocar cada escena se ve la imagen, y al hablar se mueve el medidor del micrófono. |
| 3. Conectar Twitch y YouTube | Conductor | Salir en vivo | Conectar cada cuenta una sola vez. En YouTube, además, pedir la habilitación para transmitir en youtube.com/features. | El programa puede salir en las dos plataformas a la vez. | «Salir en vivo», «+ Twitch» o «+ YouTube», y «Conectar». Se abre el navegador y ahí se acepta. | Al lado de cada cuenta se lee el nombre del canal. En YouTube, la primera habilitación puede tardar hasta 24 horas: por eso se hace días antes. |
| 4. Programar el vivo y avisar | Conductor | Salir en vivo | Crear el vivo de YouTube con título, día, hora y quién lo ve, y publicar el enlace en las redes. Twitch no se programa: sale siempre en la dirección del canal. | Los seguidores ya pueden pedir el aviso en YouTube. | «Salir en vivo», «+ YouTube», «Crear uno nuevo…» y «Crear y asignar». Después, «Copiar enlace». | El vivo está en la lista con su título y dice «público». El enlace se abre en un teléfono con otra cuenta. |
| 5. Poner título y categoría | Conductor | Canal | Escribir un solo título para todos lados y elegir el juego o la categoría de Twitch. | El mismo título en todas las plataformas, sin copiar y pegar. | «Título de hoy», «Juego o categoría en Twitch» y «Cambiar en Twitch». | Dice «Twitch está al día», y el vivo de YouTube se propone con ese título al crearlo. |
| 6. Escribir los temas y la meta | Conductor | Canal | Anotar de qué se va a hablar, un tema por línea, y la meta de la noche. Un asterisco adelante guarda la sorpresa: no sale en la página web hasta que se hable de eso. | La lista a mano durante el programa, la meta en pantalla y los capítulos del video casi hechos. | «Escribir los temas», «Guardar los temas» y «Meta del día». | Los temas aparecen en orden y la meta se ve en la escena de juego y en la página web. |
| 7. Acordar la mención paga | Conductor, Marca | Canal | Acordar qué se dice, cuánto dura y qué se muestra, y anotarla como un tema con su nombre. En Twitch y YouTube hay que avisar que es publicidad. | La mención no se olvida y queda registrado en qué minuto fue. | «Cambiar los temas» y una línea con la marca. El aviso de publicidad se activa en la página de cada plataforma. | La marca aprobó el texto y la mención está en la lista de temas. |
| 8. Mandar el enlace al invitado | Conductor, Invitado | Invitados | Mandarle su enlace con el día, la hora y tres pedidos: auriculares, wifi cerca y el teléfono acostado. | El invitado entra desde el navegador, sin instalar nada. | «Enlace para invitados» y copiarlo. | El invitado contesta que el enlace le abre. |

### Una hora antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 9. Probar imagen, sonido y destinos | Conductor | Salir en vivo | Usar internet por cable si se puede, mirar que estén tildadas las plataformas de hoy y grabar un minuto con el juego y la voz a la vez. Escucharlo con auriculares. | Imagen, sonido y destinos correctos antes de salir. | «Salir en vivo» para ver los destinos, y «Grabar» para el minuto de prueba. | En la prueba la voz se entiende por encima del juego, y en la lista están tildados solo los vivos de hoy. |
| 10. Comprobar que alcanza el internet | Conductor | Salir en vivo | Cada plataforma suma su propia subida: dos a 6 Mb/s piden 12, y conviene que sobre la mitad. Si no alcanza, bajar la calidad o salir en una sola. | La transmisión no se corta por falta de internet. | Una medición de velocidad en el navegador, y «Pedir» al asistente que diga si alcanza. | La subida medida es por lo menos una vez y media lo que se va a mandar. |
| 11. Elegir música que se pueda usar | Conductor | Preparar | Usar solo música propia o con permiso para transmitir. Una canción conocida puede silenciar el video o traer un reclamo, aunque suene de fondo o dentro del juego. | El video queda publicado con sonido. | El sonido del juego: apagar su música en las opciones del propio juego. | Cada canción de la lista tiene permiso para Twitch y YouTube. |
| 12. Probar al invitado | Conductor, Invitado | Invitados | Hacerlo entrar 20 minutos antes, escuchar cómo suena y contarle cómo sabe que está al aire. Mientras espera no sale. | El invitado suena parecido al conductor y no hay eco. | «Quién espera», hacerlo pasar, y «Sonido» para nivelarlo. | El conductor lo oye bien, y el invitado se ve y se escucha sin repetirse. |
| 13. Repartir el chat | Conductor, Moderador | Trabajo | Acordar qué se borra, qué se contesta y qué se le pasa al conductor. Quien modera entra desde la página de cada plataforma, con su propia cuenta. | El conductor habla y otro cuida el chat. | Los permisos de moderador se dan en Twitch y en YouTube. | El moderador borra un mensaje de prueba y desaparece. |
| 14. Avisar que falta poco | Conductor | Salir en vivo | Publicar el enlace en las redes media hora antes. Alcanza con una historia: a qué hora, dónde y qué se juega. | Llega gente antes de empezar. | «Salir en vivo» y «Copiar enlace». | El enlace publicado se abre desde otro teléfono. |
| 15. Salir con la cuenta regresiva | Conductor | Salir en vivo | Entre 5 y 10 minutos antes, poner la escena «Espera» y empezar la señal. La cuenta de cinco minutos arranca al poner la escena. Con la placa puesta se tapa la imagen y no el sonido: el micrófono queda cerrado. | El vivo está abierto en todas las plataformas y la gente va llegando. | «Salir en vivo», «Empezar con la placa de espera» y «Empezar la señal». Para que se vea la cuenta, sin la placa y con la escena «Espera». | Cada destino dice «en vivo» y «recibe la señal». En el teléfono se ve la espera, con unos segundos de atraso. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 16. Empezar de verdad | Conductor | Salir en vivo | Pasar a la escena de charla, abrir el micrófono y sacar la placa. Grabar siempre: sin grabación no hay recortes. | El público ve y oye el programa, y queda grabado. | «Salir en vivo» y «Empezar de verdad», con «Grabar también» tildado. | El botón de arriba cuenta el tiempo en rojo y al lado dice que graba. Alguien del chat confirma que se escucha. |
| 17. Mirar que siga saliendo en todos lados | Conductor, Moderador | Salir en vivo | De reojo, mirar «Dónde sale». El moderador mira cada plataforma en el teléfono. | Si se cae una sola plataforma, se ve enseguida. | «Dónde sale», en la pantalla de trabajo, o el botón «En vivo». | Dice que están todas en vivo y no aparece «No estás saliendo en todos lados.» |
| 18. Cambiar de escena | Conductor | Trabajo | Pasar de charla a juego, o al invitado, sin dejar de hablar. | El público ve lo que corresponde a cada momento. | La escena, en la tira de abajo del programa. | La escena queda marcada y arriba dice cuál está en pantalla. |
| 19. Hablar con el chat | Conductor | Trabajo | Leer juntos los mensajes de Twitch y YouTube. Mostrar en pantalla el que vale y contestar a los dos a la vez. | La gente de cada plataforma se siente leída. | «★» para mostrarlo, «?» para guardarlo como pregunta, y «Escribir en los dos chats». | El mensaje queda resaltado mientras está en pantalla, y la respuesta aparece en los dos chats. |
| 20. Leer a los suscriptores | Conductor | Trabajo | Agradecer por su nombre las suscripciones y donaciones, mostrar el mensaje y sumar a la meta. | Quien aportó se escucha nombrado y la meta avanza. | «★» en el mensaje, y «+1» en «Temas y meta». | La meta cambia en pantalla. |
| 21. Seguir los temas | Conductor | Trabajo | Al cambiar de tema, tocarlo. La hora queda anotada y de ahí salen los capítulos. | Los capítulos del video se arman solos. | «Temas y meta» y «Pasar a…». | El tema que se habla queda resaltado y el anterior, tachado. |
| 22. Hacer la mención paga | Conductor | Trabajo | Decir que es publicidad, contar lo acordado y marcar el momento para mandárselo a la marca. | La marca recibe la prueba de que salió y cuándo. | El tema de la marca en «Temas y meta», y «Marcar momento». | El momento está en la lista y se le puso el nombre de la marca. |
| 23. Marcar los mejores momentos | Conductor | Trabajo | Apenas pasa algo bueno, marcarlo. Guarda desde 25 segundos antes: no hace falta adelantarse. El nombre se pone después. | Cada marca va a ser un recorte vertical. | «Marcar momento», o Ctrl+M. | El momento aparece en «Momentos» con su minuto. |
| 24. Cambiar de juego a mitad de la noche | Conductor | Canal | Al pasar a otro juego, cambiar la categoría de Twitch: quien busca ese juego lo encuentra. No corta nada. | El canal aparece en el juego que se está jugando. | «Preparar», «Canal», «Juego o categoría en Twitch» y «Cambiar en Twitch». Después, «Volver a trabajar». | Dice «Twitch está al día» y la página del canal muestra el juego nuevo. |
| 25. Repetir la jugada | Conductor | Trabajo | Volver a mostrar los últimos segundos y comentarlos. Después vuelve sola a la escena anterior. | El público ve de nuevo lo que se perdió. | «Repetir». | Se ve la repetición y, al terminar, vuelve la escena. |
| 26. Conversar con el invitado | Conductor, Invitado | Trabajo | Presentarlo, pasar a la escena con los dos y dejarlo hablar. Si es un podcast, pedir que se grabe aparte. | La charla se ve con los dos en pantalla. | La escena «Con invitado» o «Dos planos». | Los dos se ven y se oyen al mismo volumen. |
| 27. Hacer una pausa | Conductor | Trabajo | Ir a buscar agua sin cortar: pone la escena de pausa y cierra el micrófono. Al volver, abre el micrófono y vuelve a la escena. | El público ve que ya volvés y no se oye la pieza. | «Pausa», y «Volver» al regresar. | El botón queda marcado y debajo dice «Volver». Al regresar, «Micrófono» dice «Abierto». |

### Imprevistos

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué se ve | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|---|
| 28. Aparece algo privado en pantalla | Conductor | Trabajo | Tapar primero y pensar después: corta la imagen y el sonido de una vez. Cerrar lo que apareció y recién ahí destapar. La grabación y el video publicado tienen lo que salió antes de tapar: después se recorta en YouTube Studio. | Nadie ve ni oye nada más hasta destapar. | Se abrió un mensaje, una clave o la dirección, o entró alguien a la pieza. | «Privacidad». La misma tecla destapa. | El botón queda rojo y dice «Nadie ve ni oye». |
| 29. Se corta la transmisión | Conductor | Salir en vivo | No cortar: el programa vuelve a conectar solo y la grabación sigue en la computadora. Cerrar descargas y revisar el cable. Si pasan unos minutos, usar el internet del teléfono y avisar en las redes. | La transmisión vuelve al mismo enlace y no se pierde nada de la grabación. | El botón «En vivo» se pone amarillo y dice «Reconectando», o el chat avisa que no se ve. | Nada al principio. Si hay que explicar, la placa «Dificultades técnicas» en «Salir en vivo». | El botón vuelve a rojo y en el teléfono se ve otra vez. |
| 30. Se cae una sola plataforma | Conductor | Trabajo | Seguir: la otra no se entera. Decirle a la gente de la que anda que la otra está volviendo. Si no vuelve, cortarla sola y salir de nuevo. | Una plataforma se arregla sin tocar la otra. | Aparece «No estás saliendo en todos lados.» y una plataforma en amarillo. | «Cortar» en esa plataforma y después «Salir acá». | «Dónde sale» vuelve a decir que están todas en vivo. |
| 31. No se escucha la voz | Conductor, Moderador | Trabajo | Mirar si el micrófono está cerrado: es lo más común. Si está abierto, revisar que sea el correcto y desenchufarlo y enchufarlo. | La voz vuelve sin cortar el programa. | El chat escribe que no se oye. | «Micrófono», y «Sonido» en «En vivo». | «Micrófono» dice «Abierto» y el chat confirma. |
| 32. El juego se ve negro | Conductor | Trabajo | Pasar a la escena de charla y seguir hablando. Poner el juego en ventana sin bordes en sus opciones, que es lo que más lo arregla, y volver a la escena. | El público no mira un cuadro negro mientras se arregla. | La miniatura o el programa muestran el juego en negro. | La escena «Charla» y, cuando se arregla, «Juego». | En la miniatura de «Juego» se ve la partida. |
| 33. La computadora no da más | Conductor | Trabajo | Cerrar el navegador y lo que no se use, y ponerle un límite de cuadros al juego. Si sigue, cortar una de las plataformas: manda la mitad. | El vivo vuelve a verse fluido. | El juego y el video van a los saltos, o el chat dice que se ve trabado. | Las opciones del juego y, si hace falta, «Cortar» en una plataforma. | En el teléfono se ve sin saltos durante un minuto. |
| 34. Se va el invitado | Conductor, Invitado | Trabajo | Pasar a la escena de charla y seguir con el chat. El invitado vuelve a entrar con el mismo enlace. | El programa sigue sin un cuadro vacío. | El cuadro del invitado se congela o queda negro. | La escena de charla, y «Quién espera» cuando vuelve. | El invitado está de nuevo en la lista y se oye. |
| 35. Llega una ola de insultos | Moderador | Trabajo | No leerlos en voz alta. El moderador activa el modo solo seguidores y borra. El conductor sigue con el programa. | El ataque se queda sin público. | Entran muchos mensajes seguidos de cuentas desconocidas. | En la página de Twitch o YouTube, el modo solo seguidores o suscriptores. | Dejan de entrar mensajes de cuentas nuevas. |
| 36. Está al aire y no graba | Conductor | Trabajo | Empezar a grabar ya: lo que sigue se salva. Lo anterior se baja después de la plataforma. Si falta lugar, borrar grabaciones viejas. | Desde ahí hay copia propia y recortes. | En «Dónde sale» aparece «No estás grabando: sin eso no hay recortes.» | «Grabar ahora». | Arriba dice que graba y el tiempo corre. |

### Cierre

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 37. Despedirse | Conductor | Trabajo | Agradecer, decir cuándo es el próximo y recordar dónde ver los recortes. | El público sabe cuándo volver. | La escena «Cierre». | Se ve la escena de cierre. |
| 38. Terminar el vivo | Conductor | Salir en vivo | Esperar unos 15 segundos por el atraso y recién ahí terminar en todas las plataformas. Parar la grabación al final. | El vivo queda cerrado en todas las plataformas y la grabación, guardada. | «Salir en vivo» y «Terminar». Por último, el botón «Graba», que para la grabación. | El botón vuelve a decir «Salir en vivo» y en el teléfono las plataformas muestran que terminó. |
| 39. Hacer los recortes verticales | Conductor | Terminar | Ponerles nombre a los momentos, sacar los que no valen y hacer los recortes de una vez. | Un video vertical por momento, con la cámara arriba y el juego abajo. | «Momentos y recortes» y «Hacer los recortes verticales». | Dice cuántos recortes están listos y «Abrir la carpeta de recortes» los muestra. |

### Después

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 40. Revisar lo que quedó publicado | Conductor | Salir en vivo | Abrir el video en cada plataforma: mirar los avisos por música, recortar el principio de espera y cualquier cosa privada. En Twitch los videos se borran solos después de un tiempo: bajar lo que valga. | El video queda publicado, con sonido y sin nada privado. | El enlace del vivo, en el navegador. Los avisos por música se ven en YouTube Studio y en el panel de Twitch. | El enlace se abre desde otra cuenta y se oye entero. |
| 41. Poner los capítulos | Conductor, Editor | Terminar | Copiar los capítulos que salieron de los temas y pegarlos en la descripción del video. | Quien llega tarde encuentra lo que busca. | «Copiar los capítulos». | En YouTube la barra del video aparece dividida por temas. |
| 42. Elegir y retocar los recortes | Editor | Terminar | Mirar los recortes, elegir tres o cuatro, ajustar el corte y sumar subtítulos en su programa de edición. | Los recortes de los próximos días. | «Abrir la carpeta de recortes». | Cada uno se entiende sin sonido y engancha en los dos primeros segundos. |
| 43. Publicar los recortes | Conductor, Editor | Terminar | Subirlos uno por día a TikTok, Reels y Shorts, con el enlace al próximo vivo. Mandarle a la marca el recorte de su mención. | Gente nueva que llega al canal. | Arrastrar cada archivo de la carpeta a la página de cada red. | Cada recorte publicado lleva al canal, y la marca confirmó que recibió el suyo. |
| 44. Dejar momentos para quien no llegó | Conductor | Trabajo | Elegir qué momentos se ven en la página web, para que quien llega tarde vaya directo. | La página muestra lo mejor de la noche con su minuto. | «◉» al lado de cada momento. | El momento aparece en la página web. |
| 45. Dejar listo el próximo | Conductor | Trabajo | Vaciar la lista de momentos y dejar los temas para otra vez. La grabación y los recortes no se tocan. | La próxima noche empieza en dos minutos. | «Temas y meta», «Otra noche» y «Empezar otra». | Los temas están pendientes y no hay momentos. |

**Al final queda:** El vivo publicado en cada plataforma, la grabación, los capítulos y un video vertical de cada momento marcado.

**Lo que la ventana todavía no hace:**

- **Programar el vivo y avisar:** Repetir solo el vivo de cada semana.
- **Poner título y categoría:** Cambiar el título de un vivo de YouTube que ya se creó, y usar una imagen y una descripción distintas en cada plataforma.
- **Elegir música que se pueda usar:** Avisar cuando suena una canción con derechos.
- **Repartir el chat:** Borrar mensajes o silenciar a alguien desde el chat junto.
- **Leer a los suscriptores:** Sumar solas a la meta las suscripciones y donaciones.
- **Marcar los mejores momentos:** Marcar con una tecla mientras el juego ocupa toda la pantalla.
- **Aparece algo privado en pantalla:** Un retardo propio, para tapar antes de que llegue al público.
- **Hacer los recortes verticales:** Ponerle subtítulos al recorte.
- **Publicar los recortes:** Subir los recortes a las redes desde el programa.

## OurMatch: una jornada, de la lista de equipos al campeón

Que quien no pudo ir a la cancha vea el partido, sepa cómo van y entienda cómo sigue la llave, con una sola persona a cargo. [El prompt](../../versiones/deportes/asistente/es/prompt.md).

- **Operador:** Transmite desde el borde de la cancha con una notebook. Casi siempre está solo y tiene diez minutos entre partido y partido.
- **Delegado de la liga:** Trae los equipos y el reglamento, y a la noche necesita los resultados.
- **Planillero:** Lleva los goles y las tarjetas al lado de la cancha. Si no hay, lo hace el operador.
- **Árbitro:** Tiene la última palabra: confirma el resultado y corrige un gol mal anotado.
- **Relator:** Relata en la cancha o a distancia, con un enlace. Puede ser su primera vez con un micrófono.

### Días antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 1. Elegir partido o torneo | Operador, Delegado de la liga | Inicio | Elegir «Torneo» para una jornada con varios partidos o «Partido» para uno solo. Si es otra fecha del mismo torneo, abrir el proyecto de la vez pasada: ya tiene los equipos y los resultados. | Un proyecto con sus escenas, su marcador y su página. | La tarjeta «Torneo» o el proyecto guardado, en el inicio. | Se abre la pantalla de trabajo con el nombre del torneo arriba. |
| 2. Cargar los equipos | Delegado de la liga, Operador | Equipos | Pegar la lista de equipos, uno por renglón. Después, revisar el nombre corto y el color de cada uno, y si se tienen, los números de los jugadores. | El marcador, la llave y la página con los nombres y los colores de cada club. | «Preparar», «Equipos», y pegar. Al armar los partidos, cada equipo aparece con su círculo de color y «Números» para su lista. | La cantidad de equipos es la de la lista de la liga y no hay dos nombres cortos iguales. |
| 3. Armar los partidos | Delegado de la liga, Operador | Equipos | Decir cómo se juega (el que pierde queda afuera, todos contra todos, o grupos y después llave), cuánto dura cada tiempo, a qué hora es el primer partido, cada cuánto y en cuántas canchas. Si se juega todos los sábados, «Una fecha por semana». El programa hace los cruces y los horarios, y evita que un equipo juegue dos seguidos. | Todos los partidos en orden, con su hora y su cancha, y la llave dibujada. | El formato, la hora y «Armar los partidos». En una liga, abajo, los puntos y el desempate del reglamento. | En «Resultados» están todos los partidos y en «Llave» se ve el camino hasta la final. El delegado lo compara con su planilla. |
| 4. Decidir si se ven los nombres | Delegado de la liga, Operador | Equipos | En divisiones menores, dejar apagados los nombres: el público ve «Nº 9» en la imagen y en la página. Prenderlos solo si las familias lo autorizaron. | Ningún nombre de un menor sale sin permiso. | «Preparar», «Equipos», y el botón de «¿Se muestran los nombres?». | Se anota un gol de prueba, se mira la página en un teléfono y se deshace. |
| 5. Sumar a los patrocinadores | Operador | Entretiempo | Cargar los carteles y los videos de quienes ponen plata. Salen en el entretiempo, con la pelota parada. | Una vuelta de carteles lista para el entretiempo. | «Preparar», «Entretiempo», y sumar las imágenes en «Patrocinadores» y los videos en «Música y videos». | Se pasa la lista una vez y se lee cada marca desde lejos. |
| 6. Dejar lista la página | Operador | Página | Prender la página del torneo y mandar el enlace antes del sábado. Las familias ven la hora de su partido, la llave y la tabla, y el día del partido, el vivo. | Un solo enlace que sirve todo el torneo. | «Preparar», «Página», y copiar el enlace. | Se abre en un teléfono con datos y están los partidos con su hora. |
| 7. Conectar la cuenta del club | Operador | Salir en vivo | Conectar la cuenta de YouTube o Facebook del club, una sola vez. En YouTube, además, pedir la habilitación para transmitir en youtube.com/features. | El programa puede crear los vivos del club. | «Salir en vivo», «+ YouTube» y «Conectar». Se abre el navegador y ahí se acepta. | Al lado de la cuenta se lee el nombre del canal. En YouTube, la primera habilitación puede tardar hasta 24 horas: por eso no se deja para el sábado. |
| 8. Crear un vivo para toda la jornada | Operador | Salir en vivo | Crear un solo vivo para todos los partidos: es un solo enlace para mandar y no hay que cortar entre uno y otro. Un vivo por partido conviene solo si cada club quiere el suyo. En divisiones menores, «No listado». | El vivo creado y el enlace en el grupo de WhatsApp antes del sábado. | «Salir en vivo», «+ YouTube», «Crear uno nuevo…» y «Crear y asignar». Después, «Copiar enlace». | El vivo aparece con su título y quién lo ve. El enlace se abre en un teléfono con otra cuenta. |

### Una hora antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 9. Poner la cámara | Operador | Cámaras | Conectar la cámara, o usar un celular: abre el enlace de invitado en su navegador y elige la cámara de atrás. Ponerla en la mitad de la cancha, en alto, con el sol a la espalda. | La cancha entera en la imagen, con el marcador arriba. | «Preparar» y «Cámaras». Al celular, «Aceptar» en «Quién espera». | En las escenas se ven los dos arcos y el celular está enchufado a un cargador. |
| 10. Probar el relato | Relator, Operador | Relato | Pasarle el enlace al relator, o ponerle un micrófono en la cancha. Que diga la formación de los dos equipos mientras se nivela su voz con el ruido de la tribuna. | Se entiende el relato por encima de la tribuna. | «Preparar», «Relato», y mover los niveles en «Sonido». | En un minuto grabado se entiende cada nombre. Sin relator, se oye el ambiente y alcanza. |
| 11. Probar imagen, sonido e internet | Operador | Salir en vivo | Revisar que el vivo tildado sea el de hoy y grabar un minuto. Con datos móviles, compartir internet desde un celular que no sea el que filma. | Imagen, sonido y destino correctos antes de que llegue la gente. | «Salir en vivo» para ver los destinos, y «Grabar» para el minuto de prueba. | La grabación se ve y se oye bien, y en la lista está tildado solo el vivo de hoy. |
| 12. Empezar la señal con la espera | Operador | Salir en vivo | Diez minutos antes del primer partido, empezar a transmitir con la placa puesta. Los padres entran y ven que están en el lugar correcto. La placa tapa la imagen, no el sonido. | El vivo abierto, con la placa del torneo. | «Salir en vivo», «Empezar con la placa de espera» y «Empezar la señal». | El destino dice «en vivo» y «recibe la señal». En el teléfono se ve la placa, con unos segundos de atraso. |

### Durante la jornada

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 13. Salir de verdad | Operador | Salir en vivo | Sacar la placa y mostrar los partidos de hoy o la cancha. Grabar también: es la copia propia del club. | El público ve la cancha y queda grabado. | «Salir en vivo» y «Empezar de verdad». | El botón de arriba cuenta el tiempo en rojo y al lado dice que graba. |
| 14. Empezar el partido | Operador, Planillero | Trabajo | Con el pitazo, tocar el botón grande de abajo, que ya dice quiénes juegan. Pone los dos equipos en el marcador, arranca el reloj y muestra la cancha. | El partido en juego en la imagen, en la página y en la llave. | El botón grande, «Empezar» con los dos equipos. | El marcador dice 0 a 0, con los nombres correctos, y el reloj corre. |
| 15. Anotar un gol o una tarjeta | Planillero, Operador | Trabajo | Tocar «Gol» en el equipo que lo hizo. Quién lo hizo se puede decir después, tocando su número, o no decirse. Una tarjeta es igual: el color y el número. | El marcador, la página y los goleadores al día. | «Gol» del lado del equipo y, si se sabe, el número. Las tarjetas tienen su botón de color. | El número cambió en la imagen que ve el público. |
| 16. Repetir la jugada | Operador | Trabajo | Con la pelota parada, tocar una vez para preparar la jugada y otra para mostrarla. El mismo botón vuelve al partido. | El gol se ve de nuevo. | «Repetición», «Mostrar la repetición» y «Volver al partido». | Antes de que se reanude el juego, la imagen volvió a la cancha. |
| 17. Pasar el entretiempo | Operador | Trabajo | Cortar el primer tiempo: el reloj para y salen el resultado y los patrocinadores. Al volver los equipos, empezar el segundo. | Un entretiempo sin pantalla vacía y con cada marca a la vista. | El botón grande: «Entretiempo» y, al volver los equipos, «Segundo tiempo». | Pasaron todos los carteles y, al volver, la imagen es la cancha. |
| 18. Terminar y confirmar el resultado | Operador, Árbitro | Trabajo | Con el pitazo final, terminar el partido y leer el resultado al árbitro antes de aceptar. Si empataron en una llave, los penales se cargan ahí mismo, a la derecha. | El resultado oficial, la tabla recalculada y el ganador ya puesto en la ronda siguiente. | El botón grande, «Terminar el partido», y confirmar. Con penales, «Sí, terminó». | En «Resultados» el partido quedó con su número y en «Llave» el ganador avanzó. |
| 19. Encadenar el partido que sigue | Operador | Trabajo | Sin cortar el vivo ni armar nada: mientras entran los equipos, mostrar la llave o la tabla. Los dos que siguen ya están en el marcador. | El público sabe quién pasó y quién juega ahora. | «Llave» o «Posiciones», arriba de la imagen, y «Mostrar al público». Con el pitazo, otra vez el botón grande. | Arriba del marcador dice «Sigue» con la hora y la cancha del partido que viene. |
| 20. Pasar el enlace a los padres | Operador | Trabajo | Copiar el enlace de la página: ahí están el vivo, el resultado y la llave. Para los que están en la cancha, el código QR. | Una sola respuesta para el grupo, igual para todos los partidos. | «Resultados» y «Copiar el enlace», o «QR». | El enlace se abre en un teléfono con datos y muestra el partido que se juega. |
| 21. Mirar que siga saliendo | Operador | Salir en vivo | En cada pelota parada larga, mirar el botón de arriba y, una vez por partido, el teléfono. | Un problema se ve antes de que lo avisen por WhatsApp. | El botón «En vivo», que muestra cada destino. | El botón está rojo, no amarillo, y el destino dice «en vivo». |

### Imprevistos

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué se ve | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|---|
| 22. Corregir un gol | Operador, Árbitro | Trabajo | Si fue recién, deshacer. Si el partido ya terminó, abrirlo en los resultados y corregirlo: la tabla y la llave se rehacen solas. | El resultado que dice la planilla del árbitro. | El árbitro anula un gol, se tocó el equipo equivocado o la liga avisa de un error a la noche. | «Deshacer lo último», o «Resultados», el partido y «Corregir el resultado». | El marcador y la llave coinciden con la planilla. |
| 23. Se atrasa la jornada | Operador | Trabajo | Correr de una vez la hora de todo lo que falta jugar hoy. La página y la placa del fixture cambian solas. | Los padres saben a qué hora venir sin preguntar. | Un partido terminó tarde, o falta el árbitro del que sigue. | «Resultados» y «+5 min» o «+15 min». | El próximo partido muestra la hora nueva en la página. |
| 24. Se suspende un partido | Operador, Árbitro | Trabajo | Suspenderlo: el resultado y el minuto quedan guardados. Cuando la liga dé la fecha, ponerle día y hora, y ese día se sigue desde ahí. Si un equipo no se presenta, se carga el resultado que diga el reglamento. | Nada de lo jugado se pierde y el que sigue puede empezar. | El árbitro para el partido por lluvia, por un lesionado o por la luz. | «Se suspendió». Después, «Resultados», el partido y «Cambiar el horario». | El partido dice «Suspendido» en la página y el botón grande ofrece el siguiente. |
| 25. Se corta la transmisión | Operador | Salir en vivo | No cortar: el programa vuelve a conectar solo y la grabación sigue en la notebook. Seguir llevando el partido. Si pasan más de unos minutos, compartir internet desde otro celular y avisar en el grupo. | El vivo vuelve en el mismo enlace y el partido queda entero en la grabación. | El botón «En vivo» se pone amarillo y dice «Reconectando», o los padres avisan que no se ve. | Nada al principio. Si dura, la placa «Dificultades técnicas» en «Salir en vivo». | El botón vuelve a rojo y en el teléfono se ve otra vez. |
| 26. Se apaga el celular que filma | Operador | Trabajo | Pasar a otra cámara o a una placa mientras vuelve. El marcador se sigue llevando y la página lo muestra. | El público ve algo mejor que una imagen congelada. | La imagen de la cancha queda quieta o en negro. | Otra escena de la tira de abajo. Al volver a entrar el celular, «Aceptar». | La cámara volvió y está enchufada. |

### Cierre

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 27. Mostrar al campeón | Operador | Trabajo | Después de la final, poner la llave completa con el campeón y volver a la cancha para la entrega de premios. | El cierre que las familias van a guardar. | «Llave» y «Mostrar al público». | El último casillero de la llave tiene el nombre del campeón. |
| 28. Leer los premios | Operador, Delegado de la liga | Terminar | Pasarle a quien entrega los premios el goleador y la valla menos vencida: ya están contados. En la imagen, la escena «Goleadores». | La entrega sale sin buscar en papeles. | «Preparar», «Terminar», y mirar «Para los premios». | El delegado coincide con el goleador antes de anunciarlo. |
| 29. Despedir y terminar el vivo | Operador | Salir en vivo | Poner la placa, esperar unos 15 segundos por el atraso y recién ahí terminar. Dejar de grabar al final. | El vivo cerrado y la jornada entera grabada. | «Salir en vivo», «Poner la placa» y después «Terminar». Por último, «Dejar de grabar». | El botón vuelve a decir «Salir en vivo» y en el teléfono la plataforma muestra que terminó. |

### Esa noche y los días siguientes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 30. Mandar los resultados a la liga | Operador, Delegado de la liga | Terminar | Copiar la planilla: resultados, goles, tarjetas y goleadores, con los nombres cargados. Va al correo de la liga y no a un grupo. | La liga tiene los resultados esa misma noche. | «Preparar», «Terminar» y «Copiar la planilla». | El delegado los compara con las planillas firmadas y contesta que están bien. |
| 31. Mandar los resultados a las familias | Operador | Terminar | Copiar los resultados sin nombres, con el enlace de la página, y pegarlos en el grupo. | El grupo sabe cómo salió cada partido y cómo sigue la llave. | «Preparar», «Terminar» y «Copiar resultados». | El mensaje no lleva el nombre de ningún jugador. |
| 32. Dejar el video para buscar cada partido | Operador | Salir en vivo | Abrir el video, mirar quién lo puede ver y si hay avisos por música. En la descripción, pegar los minutos en que empieza cada partido. | Cada familia encuentra su partido sin mirar toda la jornada. | El enlace del vivo, en el navegador. Los minutos se copian con «Copiar los minutos», en «Terminar». | En YouTube, la barra del video muestra un tramo por partido. |
| 33. Dejar lista la próxima fecha | Operador, Delegado de la liga | Inicio | No armar otro torneo: el sábado que viene se abre el mismo proyecto y sigue por el partido que toca. | La tabla y la llave siguen donde quedaron. | El proyecto guardado, en el inicio. | Al abrirlo, el marcador dice «Sigue» con el primer partido de la fecha nueva. |

**Al final queda:** Los partidos transmitidos y grabados, los resultados en manos de la liga, y la tabla y la llave al día en la página.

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
| 1. Empezar o repetir una celebración | Voluntario, Quien preside | Inicio | Elegir una plantilla la primera vez, o repetir la de la semana pasada. Decir cómo le dicen ustedes: misa, culto, reunión, servicio. | Un proyecto con sus cámaras, sus momentos y sus letras. | «Empezar una celebración». Para repetir: «Preparar» y «Repetir y abrir». El nombre ya trae la fecha que sigue. | Arriba de la pantalla de trabajo se lee el nombre con la fecha de esta semana. |
| 2. Acordar el orden y los silencios | Quien preside, Voluntario | Música | Preguntar qué va primero, dónde hay un silencio y qué parte no se transmite. Cargarlo en ese orden. | El orden de hoy completo, con los silencios marcados. | «Sumar un momento». En los silencios, tildar «Es un momento de silencio». Las flechas cambian el orden. | Leído de arriba abajo con quien preside, no falta nada. |
| 3. Cargar las lecturas y quién lee | Quien preside, Quien lee | Música | Copiar cada texto del libro o la traducción que usan. Escribir la cita y quién lee. Pasarle la lectura a esa persona. | En pantalla sale primero quién lee y después el texto, de a poco. | «Sumar una lectura», pegar el texto y «Guardar». | Quien preside leyó la cita y el comienzo en la pantalla, y son los que eligió. |
| 4. Poner los cantos | Quien dirige la música, Voluntario | Música | Sumar los que ya están guardados. Los nuevos se pegan una sola vez y quedan para todas las semanas. | Las letras cortadas por estrofa, en el orden en que se cantan. | «Sumar a hoy» en un canto guardado, o «Canto nuevo», pegar la letra con un renglón vacío entre estrofas y «Guardar y sumar a hoy». | No aparece ningún «Sin letra cargada», y quien dirige la música leyó la letra: es la versión que cantan ellos. |
| 5. Anotar los permisos de la música | Quien dirige la música, Secretaría | Música | Ver qué cantos tienen dueño y si la comunidad tiene licencia para cantarlos, mostrarlos y transmitirlos: son tres permisos distintos. También una grabación que suena de fondo tiene dueño. | Se sabe antes qué canto puede hacer que la plataforma silencie o corte el video. | «Editar» en el canto y «Permiso para cantarlo y transmitirlo». «Mostrar la letra en la página», solo con permiso. | No queda ningún «Sin permiso anotado», o decidieron juntos qué hacer con ese canto. |
| 6. Conectar el canal de la comunidad | Voluntario, Secretaría | Salir en vivo | Se hace una sola vez, con la cuenta de la comunidad y no con la de una persona. En YouTube hay que pedir antes la habilitación para transmitir en youtube.com/features. | El programa puede armar los vivos en el canal. | «Salir en vivo», «+ YouTube» y «Conectar». También «Conectar» en «El vivo». Se abre el navegador y ahí se acepta. | Al lado de la cuenta se lee el nombre del canal. La primera habilitación de YouTube puede tardar hasta 24 horas: por eso se hace días antes. |
| 7. Armar el vivo de esta semana | Voluntario | Salir en vivo | La primera vez se cargan el nombre, el día y la hora de siempre. Después, cada semana se arma con la fecha que toca. Armarlo no transmite nada. | El vivo existe en el canal con la fecha de esta semana y el enlace se puede mandar. | En «El vivo»: «La de todas las semanas», «Armar el vivo» y «Copiar el enlace». Con «Armarlo solo cada semana» no hace falta volver. Desde «Salir en vivo» se elige otro o se crea uno suelto. | Dice «El vivo está listo» con el día y la hora. En «Salir en vivo» aparece tildado. |
| 8. Un casamiento, un bautismo o una despedida | Voluntario, La familia | El vivo | Hablar con la familia: quién lo puede ver, si queda grabado y cuánto tiempo. Se arma con enlace privado, en YouTube: Facebook no tiene. La página también se cierra: sin el enlace completo no se ve ni el nombre. | Un vivo que no aparece en el canal, y la familia tiene el enlace. | «Una fecha única», el nombre, el día y la hora. En «Quién puede verlo», «Solo con el enlace». «Armar el vivo» y «Copiar el enlace». En «Quién la puede abrir», «Solo quien recibe el enlace». | El enlace abre en otro celular, y el vivo no se ve entrando al canal. |
| 9. Cargar los avisos y los horarios | Secretaría | El vivo | Poner al día la página que siguen desde su casa: avisos, próximas celebraciones, dirección y cómo colaborar. | Una sola página con el vivo, lo que se canta, los avisos y los horarios. | «Sumar» en cada lista. Al salir de un campo queda guardado. «Copiar el enlace» o «Mostrar el QR» para la cartelera. | «Verla» la abre en el navegador con lo que se cargó. |
| 10. Acompañar a quien la sigue desde su casa | Secretaría, Quien la sigue desde su casa | El vivo | Llamar a quien está enfermo o vive lejos y abrir juntos el enlace una vez. Después lo guarda y entra solo: es el mismo todas las semanas. | Quien no puede ir sabe por dónde entrar antes de que empiece. | «Copiar el enlace» de la página y mandarlo por mensaje. En la página, «A+» agranda la letra y queda así en ese celular. | La persona contó qué dice la página, sin que se lo lean. |
| 11. Dejar todo listo para el reemplazante | Voluntario, Reemplazante | Probar | Escribir a quién llamar. Mostrarle una vez dónde se enchufa y por dónde se prende. El resto está en la lista. | Quien venga puede hacerlo sin ayuda. | «Probar», abajo de todo: «A quién llamar». | El reemplazante contó en voz alta la lista, sin preguntar. |

### La hora antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 12. Seguir la lista de antes de empezar | Reemplazante, Voluntario | Probar | Ir de arriba abajo. Lo del círculo lo revisa el programa; lo del cuadrado se tilda a mano. Cada punto dice qué hacer si falla. | No queda nada para adivinar cuando empieza. | «Probar» y cada cuadrado de la lista. | Arriba dice «Está todo. Podés empezar.». |
| 13. Probar el sonido mientras ensaya el coro | Voluntario, Quien dirige la música | Probar | Escuchar a quien preside, a quien lee y al coro, uno por vez. El coro ensayando es la prueba: después no hay otra. | Se entiende lo que se lee y el canto no satura. | En «Sonido», la barra de cada micrófono. Que suba y no llegue al rojo. | Con auriculares se entiende cada palabra. |
| 14. Acomodar las dos cámaras | Voluntario | Probar | Una general, que sirva siempre, y otra más cerca. Preguntar a quién no mostrar. | Dos tomas quietas y una a la que volver cuando hay duda. | Tocar cada escena y mirar «Lo que se ve». | Cada escena muestra la cámara que dice, sin nadie de los que pidieron no salir. |
| 15. Confirmar los cambios de último momento | Quien preside, Voluntario | Música | Preguntarle a quien preside si cambió algo: una lectura, quien lee, un canto menos. | El orden de la pantalla es el que va a pasar. | «Editar» para cambiar, «✕» para quitar, las flechas para mover. | Quien preside lo confirmó. |
| 16. Probar antes de que haya público | Voluntario, Reemplazante | Salir en vivo | Mirar que el vivo sea el de hoy y que haya internet, por cable si se puede. Grabar un minuto del ensayo y escucharlo. | Imagen, sonido y vivo correctos antes de salir. | «Salir en vivo» para ver adónde sale, y «Grabar» para el minuto de prueba. | La grabación se ve y se oye bien, y está tildado solo el vivo de hoy. |
| 17. Empezar la señal con la placa de espera | Voluntario, Reemplazante | Salir en vivo | Diez minutos antes. Quien la sigue desde su casa entra y ve que está en el lugar correcto. Cerrar los micrófonos: la placa tapa la imagen, no el sonido, y se oiría lo que se habla. | El vivo está abierto y muestra «Ya empezamos». | «Salir en vivo», «Empezar con la placa de espera» y «Empezar la señal». | En el celular se ve la placa y no se oye nada. Llega con unos segundos de atraso: es normal. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 18. Empezar de verdad | Voluntario, Reemplazante | Salir en vivo | Cuando quien preside se acerca: cámara general, micrófonos abiertos y sacar la placa. Tiene que quedar grabando. | En las casas se ve y se oye desde la primera palabra. | «Salir en vivo» y «Empezar de verdad». | Arriba, el botón cuenta el tiempo en rojo y el de al lado dice que graba. En el celular, con auriculares, se oye. |
| 19. Pasar las letras | Voluntario, Quien dirige la música | Trabajo | Mostrar la estrofa un instante antes de que se cante. Al terminar el canto, el mismo botón limpia la pantalla: nunca salta solo al canto siguiente. | Todos pueden cantar sin buscar el papel. | El botón grande, abajo a la derecha, que dice qué viene. También la barra espaciadora o un pasador de láminas. «Anterior» vuelve y «Deshacer» corrige un toque de más. | La estrofa que se ve queda marcada en la lista. |
| 20. Acompañar una lectura | Quien lee, Voluntario | Trabajo | Primero sale quién lee y la cita, con la cámara en esa persona. Después el texto, de a unas frases, al ritmo de quien lee. | Se puede leer y escuchar a la vez. | El botón grande, una vez por parte. | El texto en pantalla no se adelanta a la voz. |
| 21. Cuidar un silencio | Voluntario, Reemplazante, Quien preside | Trabajo | Cámara quieta, pantalla limpia y las manos lejos del teclado. El silencio lo termina quien preside, no el programa. | No aparece nada en pantalla y los avisos de la computadora no suenan. | «Silencio». Para terminarlo, el mismo botón. Un silencio marcado en el orden empieza al llegar. | El botón queda lleno y dice «En silencio». El botón grande no hace nada hasta terminarlo, aunque se toque sin querer. |
| 22. Cambiar de cámara despacio | Voluntario | Trabajo | Pocas veces y en un cambio de momento. Nunca de cerca a quien llora, a quien reza ni a un chico. | Una transmisión que no distrae. | La escena, abajo del programa. | «Se ve» dice, arriba, la escena que elegiste. |
| 23. Seguirla desde casa | Quien la sigue desde su casa | El vivo | Abrir el enlace, sin instalar nada ni tener cuenta. Agrandar la letra si hace falta y seguir lo que se lee y se canta. | Quien está enfermo o lejos reza a la par. | El enlace que llegó por mensaje, o el QR. | En la página se ve el video y, abajo, el momento en que van. |
| 24. Mirar que siga saliendo | Voluntario | Salir en vivo | Entre un momento y otro, nunca en un silencio: mirar el color del botón de arriba y el celular. | Un problema se ve antes de que llame alguien. | El botón «En vivo», que muestra cómo va cada lugar. | El botón está rojo, no amarillo. |

### Si algo se complica

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué se ve | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|---|
| 25. Repiten una estrofa sin avisar | Voluntario, Quien dirige la música | Trabajo | Volver a ella con un toque y seguir. Si vuelven al estribillo, después el programa sigue en la estrofa que tocaba. Si te perdiste, sacá la letra: es mejor que una equivocada. | La letra vuelve a ir con el canto. | Cantan otra vez lo mismo, o se saltean una estrofa. | «Repetir estrofa», «Estribillo», o la estrofa en la lista. «Quitar la letra» si hay duda. | Lo marcado en la lista es lo que se está cantando. |
| 26. Cambian una lectura o un canto en el momento | Quien preside, Voluntario | Trabajo | No buscar el texto apurado. Dejar la pantalla limpia y la cámara en quien lee: se escucha igual. Después seguir con lo que venga, tocándolo en la lista. | La celebración no espera al programa. | Quien lee empieza con otro texto que el cargado. | «Quitar la letra» y, después, la parte que sigue en la lista. | En pantalla no queda el texto que ya no va. |
| 27. Un silencio que nadie avisó | Reemplazante, Voluntario | Trabajo | Tocar «Silencio» y nada más. No cambiar de cámara ni arreglar otra cosa hasta que vuelvan a hablar. | Nada lo interrumpe. | Todos callan y no sabés por qué. | «Silencio». | El botón dice «En silencio». |
| 28. Se ve pero no se oye | Voluntario, Reemplazante | Probar | Mirar si se mueve la barra del micrófono. Si no se mueve, es el micrófono: pila o cable. Si se mueve, está callado en «Sonido» o el celular está en silencio. | Vuelve el sonido sin cortar el vivo. | Alguien escribe que no escucha. | «Preparar», «Probar» y, en «Sonido», el parlante del micrófono. | En el celular, con auriculares, se entiende. |
| 29. Una cámara se queda sin imagen | Voluntario, Reemplazante | Trabajo | Pasar a la otra y quedarse ahí. Arreglar la que falló en un canto, no en una oración. | La transmisión sigue con una sola cámara. | La imagen queda negra o congelada. | La escena de la otra cámara. Después, el cable y el botón de encendido de la que falló. | En «Lo que se ve» hay imagen. |
| 30. Se corta la transmisión | Voluntario, Reemplazante | Salir en vivo | No cortar ni volver a empezar: el programa se conecta solo y la grabación sigue en la computadora. Revisar el cable. Si pasan unos minutos, usar el internet del celular y avisar por el grupo de la comunidad. | Vuelve en el mismo enlace, y la celebración queda completa en la grabación. | El botón «En vivo» se pone amarillo y dice «Reconectando», o avisan que no se ve. | Nada al principio. Si hay que explicar, la placa «Dificultades técnicas» en «Salir en vivo». | El botón vuelve a rojo y en el celular se ve otra vez. |
| 31. La plataforma silencia o corta por la música | Voluntario, Quien dirige la música | Salir en vivo | El programa no puede saberlo: se ve en YouTube Studio o en el celular. Si silencia un canto, seguir. Si corta el vivo, seguir grabando y subir el video después sin ese canto. No abrir otro vivo con la misma música. | La celebración queda grabada aunque la plataforma la corte. | En el celular no se oye un canto, o dice que el video no está disponible, y acá todo parece normal. | El celular. En YouTube Studio, «Derechos de autor». | Arriba sigue diciendo que graba. |
| 32. Tocaste algo y no sabés qué pasó | Reemplazante | Trabajo | Respirar: nada de lo que hay en esta pantalla borra la celebración. Volver a la cámara general y tocar «Silencio» para limpiar la pantalla. Después, llamar a quien figura en «Probar». | En las casas se ve la imagen general, sin nada raro. | Apareció algo que no esperabas. | La escena general y «Silencio». | En «Lo que se ve» está la cámara general, limpia. |

### El cierre

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 33. Despedir y terminar el vivo | Voluntario, Reemplazante | Salir en vivo | Dejar que termine el último canto. Tapar la imagen y el sonido antes que nada: la gente se queda conversando. Recién ahí terminar el vivo y, al final, la grabación. | El vivo cerrado, la grabación guardada y ninguna conversación publicada. | «Preparar», «Terminar» y los pasos en orden: «Tapar», «Terminar el vivo» y «Dejar de grabar». También se puede terminar desde «Salir en vivo». | Dice «Ya no sale nada», y el celular muestra que terminó. La imagen y el sonido vuelven solos para la próxima. |
| 34. Comprobar la grabación y dejar todo como estaba | Voluntario, Reemplazante | Terminar | Abrir el video y mirar el principio y el final. Dejar pilas cargando, cables en su lugar y una línea para el próximo si algo anduvo mal. | La copia propia está sana antes de apagar. | «Terminar» y, en «Mirar la grabación», «Abrir la carpeta». | El video se abre, se oye y dura lo que duró la celebración. |

### Días después

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 35. Revisar lo que quedó publicado | Voluntario, Secretaría | Salir en vivo | Abrir el video en el canal: quién lo puede ver, si hay un aviso por la música y si quedó una conversación al principio o al final. | El video queda como corresponde, o se retira. | El enlace del vivo, en el navegador. Los avisos por música están en YouTube Studio. | El enlace se abre desde otra cuenta. Uno privado no aparece en el canal. |
| 36. Darle el video a la familia | La familia, Voluntario | Terminar | Mandar el enlace a quien lo pidió. Si quieren guardarlo, pasarles el archivo de la grabación. Preguntar si lo dejan publicado y hasta cuándo. | La familia lo tiene, y queda publicado solo lo que ella quiere. | En «Terminar», «Copiar el enlace», o el archivo de «Abrir la carpeta». | La familia contestó que lo pudo abrir. |
| 37. Sumarla a la página | Secretaría | Terminar | Agregar el video a las celebraciones para volver a ver, sacar los avisos viejos y cargar las próximas fechas. Un casamiento o una despedida no va acá. | Quien no pudo conectarse la encuentra en el mismo enlace de siempre. | En «Página para compartir», «Celebraciones para volver a ver»: ya trae el nombre y el enlace. «Sumar». | En la página aparece con su fecha y se abre. |
| 38. Guardar lo aprendido | Voluntario, Reemplazante, Quien dirige la música | Preparar | Hablar cinco minutos: qué estrofa faltó, dónde hubo un silencio sin marcar, qué costó. Corregirlo ahora, en el proyecto que se va a repetir. | La semana que viene empieza mejor que esta. | «Preparar» y «Repetir y abrir», para la semana que viene. «Editar» en el canto que tenía un error. | El proyecto nuevo ya tiene la fecha y las correcciones. |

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
| 2. Sumar los materiales | Docente | Materiales | Arrastrar el PDF, la presentación, la guía o la planilla. A cada uno, ponerle un título que entienda un alumno y decir a qué tema corresponde. | Los materiales están listos para mostrarlos en clase, y el curso los encuentra ordenados por tema. | «Agregar documentos…». En lo que es solo tuyo, como las respuestas, apagá «Público en la web del evento». | «¿Está todo listo?», en «Probar», dice cuántos hay. Lo que apagaste dice «privado». |
| 3. Dejar la tarea | Docente | Preparar | Escribir el tema, qué van a saber al terminar y qué hay de tarea: qué hacer, para cuándo y qué llevar. Una tarea por renglón, con palabras que entienda una familia. Si se quita una sin querer, «Volver a ponerla». | La tarea sale en la página de la clase, con su fecha, y cada alumno la puede tildar en su celular. | En «La clase y la tarea»: el renglón, la fecha en la lista de días y «Agregar». | La tarea queda en la lista con su día, por ejemplo «Para el lunes 28 de diciembre». |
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
| 11. Abrir el vivo con la placa de espera | Docente | Salir en vivo | Solo si se transmite. Diez minutos antes, empezar con la placa «La clase ya empieza». Tapa la imagen y no el sonido: con el micrófono abierto se escucha lo que se habla en el aula. | El que entra ve que está en el lugar correcto y no ve el aula todavía. | «Silenciar» el micrófono en «Sonido», en «Probar». Después «Salir en vivo», «Empezar con la placa de espera» y «Empezar la señal». | El destino dice «en vivo» y «recibe la señal», y en el celular se ve la placa sin sonido. |

### Durante la clase

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 12. Tomar asistencia | Docente, Ayudante | Asistencia | Los que entran desde su casa con su nombre se marcan solos. Marcar a todos los demás como presentes en el aula, de un toque, y después desmarcar a los que faltaron. Si alguien entró como «iPhone de Ana», elegir quién es. | La asistencia del día, con quién estuvo en el aula y quién en su casa. | «Los demás están en el aula». Después, el botón verde del que faltó, para desmarcarlo. | Arriba dice, por ejemplo, «33 de 35 · 5 en su casa». Contá las sillas: tiene que dar. |
| 13. Empezar la clase | Docente | Trabajo | Un solo botón pone el primer tema y empieza a grabar. | La clase corre, los alumnos que están en su casa la ven y queda grabada. | «Empezar la clase». | Arriba dice «Graba» y corre el tiempo. |
| 14. Explicar con láminas y pizarrón | Docente, Alumno en el aula, Alumno en su casa | Trabajo | Pasar las láminas y cambiar entre el docente, la lámina y el pizarrón. Lo que está en «Lo que se ve» es lo que ven todos, en el aula y en su casa. | El curso sigue el tema y el docente ve cuál viene. | «Siguiente lámina», o la miniatura de la escena. | El tema en curso está marcado en «Temas». Preguntale a uno de los que están en su casa si se lee la letra más chica. |
| 15. Dar la palabra al que está en su casa | Docente, Ayudante, Alumno en su casa | Trabajo | El alumno toca la mano en su celular. El docente lo ve arriba de «En casa» y le da la palabra: se lo ve y se lo escucha en el aula. | El que está en su casa participa igual que el del aula. | «Dar la palabra» y, cuando terminó, «Terminó». | El renglón se pone verde y dice «Habla…». |
| 16. Responder preguntas escritas | Docente, Ayudante, Alumno en su casa | Trabajo | El que no tiene buena señal o no se anima a hablar escribe la pregunta. Entre los que tienen la misma duda la votan. El docente responde y la descarta. | Las dudas se responden en orden, sin perder ninguna. | «Mostrarla» y, al terminar, «Respondida» o «Descartar». | La pregunta respondida sale de la lista. |
| 17. Preguntarle a todo el curso | Docente, Alumno en el aula, Alumno en su casa | Trabajo | Preguntar si se entendió, o hacer una pregunta con opciones. Los del aula y los de su casa contestan con el celular, sin poner su nombre. El que no tiene celular levanta la mano y se lo suma a ojo. | El docente ve cuántos entendieron y decide si repasa. Al cerrar, los que contestaron ven los totales, sin nombres. | «¿Se entendió?», «A, B, C o D» u «Otra…». Después, «Cerrar y ver» y, cuando ya lo miraste, «Listo». | «Contestaron 20» sube mientras responden. Si queda en cero, «Copiar el enlace para contestar» y mandalo al grupo. |
| 18. Dar una consigna con tiempo | Docente, Alumno en el aula, Alumno en su casa | Trabajo | Escribir qué tienen que hacer y elegir los minutos. En la página de la clase, cada alumno ve la consigna y cuánto falta. | Los del aula y los de su casa trabajan con el mismo reloj, y el docente camina entre los bancos. | «Consigna…», el texto y «5 min», «10 min» o «15 min». Si hace falta, «2 minutos más». Al final, «Listo». | Se lee «Quedan 4:59» y baja. En el celular de un alumno se ve lo mismo. |
| 19. Elegir quién contesta | Docente, Alumno en el aula | Trabajo | Que elija el programa, entre los presentes y sin repetir hasta que pasen todos. Así no contestan siempre los mismos. El nombre lo ve solo el docente: no sale en la página ni en la grabación. | Un alumno distinto cada vez. | «¿Quién contesta?». | Dice «Le toca a…». Si pide tomar asistencia, todavía no hay presentes. |
| 20. Sacar la placa cuando empieza la clase | Docente | Salir en vivo | Solo si se transmite. Con la cámara puesta en el docente y no en los alumnos, abrir el micrófono y sacar la placa. | Los que miran ven y oyen la clase desde el principio. | «Silenciado: abrir» en «Sonido», y después «Salir en vivo» y «Empezar de verdad». | El botón de arriba cuenta el tiempo en rojo. En el celular, con auriculares, se ve y se oye. |
| 21. Mirar que siga saliendo | Docente, Ayudante | Salir en vivo | Solo si se transmite. Mirar el botón al cambiar de tema. Si hay ayudante, mira el celular. El docente no lee el chat de YouTube: las preguntas entran por la clase. | Un problema se ve antes de que lo avise una familia. | El botón «En vivo», que muestra el destino. | El botón está rojo, no amarillo, y el destino dice «en vivo». |

### Si algo sale mal

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué se ve | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|---|
| 22. Tapar la clase | Docente | Trabajo | Tapar primero y resolver después. La transmisión y la grabación quedan en negro y sin sonido hasta volver. | Lo que no tenía que verse deja de verse enseguida. | Se ve a un alumno sin permiso, hay una pelea, alguien se descompone o aparece algo privado en la pantalla. | «Tapar la clase» y, cuando pasó, el mismo botón: «Volver a mostrar». | «Lo que se ve» queda negro y el botón está rojo. Lo que ya se grabó no se borra: anotá el minuto. |
| 23. No se escucha al docente | Docente, Alumno en su casa | Probar | Parar un momento. Fijarse que el micrófono esté enchufado y sin silenciar. Si no vuelve, usar el micrófono de la computadora y hablar cerca. | Los que están en su casa vuelven a escuchar. | Los que están en su casa escriben que no escuchan, o la barra del micrófono no se mueve. | En «Sonido», «Silenciado: abrir» si está en rojo, y el volumen. | La barra del micrófono se mueve al hablar y uno de los que están en su casa lo confirma. |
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
| 31. Dejarle la clase al que faltó | Docente, El que faltó | Terminar | Revisar qué materiales se ven y pasar el enlace. El que faltó abre la página en el celular, lee los temas, baja la guía y ve la tarea. Si se le manda el video, van también los minutos de cada tema: así mira solo lo que se perdió. Si la clase salió por YouTube, en la página toca un tema y el video se abre en ese minuto. | El que faltó tiene los temas, los materiales y la tarea en un solo lugar. | «Copiar el enlace de la clase» y «Copiar los minutos de cada tema». | Abrí el enlace en tu celular, con los datos: se ven los temas y se bajan los materiales. No aparece ningún nombre de alumno. Lo que escribiste vos en un título o en un archivo sí se ve. |
| 32. Contestar «¿qué hay de tarea?» | Familia, Docente | Terminar | Mandar el mismo enlace al grupo de las familias. Se abre sin registrarse ni instalar nada. | La familia lee la tarea sola, sin escribirle al docente a la noche. | «Copiar el enlace de la clase». | Una persona que no conoce el programa encuentra la tarea en menos de un minuto. |
| 33. Revisar lo que quedó en YouTube | Docente, Dirección | Salir en vivo | Abrir el video, ver que siga «No listado» y mirar los minutos en que se movió la cámara. Si se ve o se nombra a un alumno sin permiso, pasarlo a «Privado» y avisar a la dirección. Lo mismo vale para una grabación subida a mano. | Queda publicado solo lo que la escuela puede mostrar. | El enlace del vivo, en el navegador. La visibilidad se cambia en YouTube Studio. | El enlace se abre desde otra cuenta y el video no aparece al buscarlo en YouTube. |
| 34. Repetir la clase para otro curso | Docente | Preparar | Copiar la clase, abrir la copia y cambiar la lista. Antes de pasar el enlace, borrar en la copia lo del otro curso: las grabaciones, las preguntas y la asistencia. | La misma clase, con sus temas y materiales, lista para el otro curso. | «Repetir para otro curso» y «Crear la copia». En la copia, «Asistencia» y «Empezar de cero». | En la copia, la asistencia dice «0 de…», los temas vuelven al primero y la página no muestra preguntas viejas. |

**Al final queda:** La clase grabada, la asistencia entregada y los materiales y la tarea en una página para el curso.

**Lo que la ventana todavía no hace:**

- **Dejarle la clase al que faltó:** La página publicada con la computadora apagada: hoy funciona mientras la del docente esté prendida. Y un archivo de video por tema: hoy es uno solo, con el minuto de cada uno.
- **Repetir la clase para otro curso:** Una copia para otro curso que deje afuera sola las grabaciones, las preguntas y la lista: hoy se copia todo.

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
| 4. Sumar lo que hay que leer antes | Quien organiza | Preparar | Cargar los números, la propuesta o el contrato. Lo que no tiene que ver todo el que recibe el enlace se saca de la página: igual lo podés mostrar en la reunión. | Los documentos quedan listos para leer y para mostrar. | «Elegir archivos…», o arrastrarlos. El interruptor de cada uno dice si está en la página. | Debajo de cada uno se lee quién lo ve. «Abrir» muestra la última versión. |
| 5. Abrir la entrada desde afuera | Quien organiza | Invitar | Si alguien se conecta desde otro lugar, prender el acceso por internet. Se hace antes de mandar el enlace, porque el enlace cambia. | El enlace anda desde cualquier lugar. | «Que entren desde afuera». | Desaparece el aviso de que anda solo en tu red. Abrilo en un teléfono con los datos móviles, sin el wifi. |
| 6. Mandar un solo enlace | Quien organiza, Invitado de afuera | Invitar | Poner el día y la hora, sumar a cada persona con su correo, o pegar la lista entera, y mandar la invitación. Ya dice los temas, que no hay que instalar nada y que puede grabarse. | Cada uno tiene en un mensaje cuándo es, por dónde entra y qué se va a tratar. | «Nombre, o pegá la lista» y «Sumar». Después, «Escribir el correo» o «Copiar la invitación». | Mandátela a vos y abrila en el teléfono: tiene que pedir tu nombre y nada más. |
| 7. Mirar los temas y agendar | Quien se conecta a distancia, Quien viene diez minutos, Invitado de afuera | Invitar | Abrir la página de la reunión, leer lo marcado y ver a qué hora es cada tema. El que viene para uno solo ya sabe cuándo entrar. | Llegan sabiendo de qué se habla. | El segundo enlace de la invitación y «Agendar la reunión». | La página muestra la lista de temas con su hora. Si dice «Reunión privada», el enlace se cortó al copiarlo. |
| 8. Preparar los subtítulos | Quien organiza, Quien necesita leer lo que se dice | Probar | Si alguien necesita leer, poner los subtítulos y probarlos con el micrófono de la sala. La primera vez se baja el reconocimiento de voz: hacerlo un día antes. Mandar también los documentos. | Lo que se dice en la sala aparece escrito abajo, para todos. | «Poner subtítulos». La primera vez, antes, «Bajar». | Hablá desde la punta de la mesa: la frase aparece en «Lo último» y en la imagen. Preguntale a quien los usa si le alcanza el tamaño. |
| 9. Recordarla el día antes | Quien organiza | Invitar | Mandar otra vez la misma invitación, con los temas ya cerrados. Preguntar quién no viene y a quién le pasa su tema. | Nadie busca el enlace a último momento. | «Copiar la invitación» o «Escribir el correo». | Los que llevan un tema te contestaron que vienen. |
| 10. Solo si se transmite: decidirlo y avisar | Quien organiza | Transmitir | Una reunión no sale a internet. Si hace falta (una presentación abierta, un anuncio a toda la empresa), decidir quién la va a ver, avisar a todos los que participan y pedir en la plataforma el servidor y la clave. | Todos aceptaron salir, y el destino está cargado. | En «Transmitir», tildar las tres confirmaciones y «Salir en vivo». Ahí, «+ Otro (servidor y clave)». | El destino aparece en la lista. En la plataforma, el vivo no está en público si no lo decidieron así. |

### Una hora antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 11. Preparar la sala | Quien organiza | Probar | Encender la tele, elegir la cámara y el micrófono de la mesa y sentarse en el lugar más lejano a hablar. Dejar un solo micrófono y un solo parlante abiertos en la sala: dos hacen eco. | Los de afuera ven a toda la mesa y la escuchan. | «Cámaras y fuentes» y «Sonido». «¿Está todo listo?» dice qué falta y qué hacer. | En «¿Está todo listo?» se tilda «La sala se escucha», y en la imagen entran todas las sillas. |
| 12. Probar con alguien de afuera | Quien organiza, Quien se conecta a distancia | Invitar | Entrar con el teléfono, o pedirle a uno de los que están lejos que entre cinco minutos antes, y hablar con él. | Se sabe antes de empezar si alguien no escucha. | El enlace de la invitación y «Admitir». | En «Probar» se tilda «Ya entró alguien con el enlace». Vos lo escuchás, él te escucha, y no se oye a sí mismo repetido. |
| 13. Dejar listo lo que se va a mostrar | Quien organiza | Reunión | Abrir el documento en la página que hace falta y cerrar en la computadora lo que no tiene que verse. | El documento aparece con un toque. | «Mostrar un documento» y «Escenas». | Desde la otra punta de la mesa se leen los números. |
| 14. Solo si se transmite: empezar con la placa | Quien organiza | Salir en vivo | Diez minutos antes, empezar la señal con la placa de espera y los micrófonos cerrados. La placa tapa la imagen, no el sonido. | El público ve la placa y nadie escucha la charla previa. | «Empezar con la placa de espera» y «Empezar la señal». | En un teléfono se ve la placa y no se oye nada. |

### Durante

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 15. Dejar entrar | Quien organiza, Quien se conecta a distancia, Invitado de afuera | Trabajo | Admitir a los que esperan mirando el nombre. Si hay alguien que no reconocés, preguntar antes. Saludar al de afuera y decirle quiénes están. | Está quien tiene que estar, y nadie más. | «Admitir», en «A distancia». | Los nombres de «A distancia» son los que invitaste. |
| 16. Avisar y grabar | Quien organiza, Quien se conecta a distancia, Invitado de afuera | Trabajo | Preguntar en voz alta si alguien no quiere que se grabe. Recién entonces, grabar. Si alguien no quiere, no se graba: la minuta alcanza. | Todos saben que se graba, los de la sala y los de afuera. | «Grabar» y, si nadie se opuso, «Sí, grabar». | El botón cuenta el tiempo. El que entró por el enlace ve arriba «Se está grabando». |
| 17. Empezar con el primer tema | Quien organiza | Trabajo | Decir a qué hora se termina y arrancar. | El primer tema queda marcado y corre su tiempo. | «Empezar la reunión». | Arriba de los temas se lee «Termina a las…». |
| 18. Llevar cada tema a tiempo | Quien organiza | Trabajo | Cuando faltan dos minutos, pedir la decisión. Si hace falta más, sumar cinco y decir de qué tema salen. Si no se puede decidir hoy, anotarlo sin resolver. | Los temas importantes no se quedan sin tiempo. | «Siguiente tema» o «+5 min». | La hora de «Termina a las…» sigue siendo la que prometiste. |
| 19. Anotar en el momento | Quien toma nota, Quien organiza | Trabajo | Antes de pasar de tema, leer en voz alta lo acordado: qué, quién y para cuándo. Si nadie dice «yo», todavía no hay acuerdo. | Cada tarea con una persona y una fecha. | «Tarea», «Decisión» o «Sin resolver», el nombre, la fecha y «Anotar». | Ninguna línea dice «falta quién» ni «falta fecha». |
| 20. Dar la palabra a los de lejos | Quien organiza, Quien se conecta a distancia | Reunión | En cada tema, preguntar primero a los que están a distancia: son los que no pueden interrumpir. Cuando alguien levanta la mano, terminar la frase y pasarle la palabra. | Los de lejos opinan tanto como los de la mesa. | El que está lejos toca la mano en su pantalla y aparece «pide la palabra». Cuando terminó, «Ya habló». | Al cerrar cada tema habló al menos una persona de afuera. |
| 21. Mostrar de qué se habla | Quien organiza, Quien se conecta a distancia, Quien necesita leer lo que se dice | Trabajo | Pasar al documento cuando se habla de un número y volver a las caras cuando se discute. Decir en voz alta qué se está mostrando. | Todos miran lo mismo. | La escena, en la tira de abajo. | La escena marcada es la que querías, y el de lejos confirma que la lee. |
| 22. Tratar el tema de quien se va | Quien viene diez minutos, Quien organiza | Trabajo | Cuando llega, saltar a su tema, contarle en una frase dónde están y anotar su decisión antes de que se vaya. | Decide en diez minutos y la reunión sigue donde estaba. | «Tratar» en su tema. Al terminar, «Volver» en el que quedó a medias. | Su decisión quedó anotada, y el otro tema retomó con el tiempo que le quedaba. |
| 23. Hablar algo sin el invitado de afuera | Quien organiza | Reunión | Despedir al cliente antes de hablar de precios o de personas, y dejar de grabar. | Lo reservado queda entre los que corresponden. | «Despedir», al lado de su nombre. Para cortar la grabación, el mismo botón de «Grabar». | En «A distancia» ya no está su cara, y el botón vuelve a decir «Grabar». |
| 24. Entrar tarde sin frenar a nadie | Quien se conecta a distancia, Quien viene diez minutos, Quien no pudo venir | Terminar | Abrir la página de la reunión antes de entrar: dice qué se trata ahora y qué ya se decidió. Entrar con el micrófono cerrado. | Nadie repite lo hablado. | El enlace de la página y después «Entrar a la reunión». | Sabe qué tema es antes de hablar. |
| 25. Solo si se transmite: empezar de verdad | Quien organiza, Quien se conecta a distancia, Invitado de afuera | Salir en vivo | Decir «estamos saliendo», poner la escena, abrir los micrófonos y sacar la placa. Si aparece algo reservado, volver a poner la placa y cerrar los micrófonos. | Se ve lo que decidieron mostrar. | «Empezar de verdad». Para tapar, «Poner la placa». | Los que entraron por el enlace leen arriba que se transmite en vivo. |

### Imprevistos

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué se ve | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|---|
| 26. Alguien no puede entrar | Quien se conecta a distancia, Invitado de afuera, Quien organiza | Invitar | Pedirle que abra el enlace completo en Chrome, Edge, Firefox o Safari, y no dentro de otra aplicación. Si el enlace no abre nada, mirar si está prendido el acceso desde afuera. Mientras tanto, que llame por teléfono. | Entra, o al menos escucha. | Avisa que el enlace no abre o que le pide un PIN. | «Copiar solo el enlace» para mandárselo otra vez. | Su nombre aparece en «Quién espera». |
| 27. No se escucha a alguien | Quien organiza, Quien se conecta a distancia | Probar | Mirar si su nivel se mueve. Si no se mueve, el problema es su micrófono: que lo prenda en la barra de abajo o dé permiso en el navegador. Si se mueve, está cerrado en «Sonido». | Se lo escucha sin parar la reunión. | Mueve la boca y no se oye. | «Sonido». | Dice una frase y la mesa la repite. |
| 28. Hay eco o un chillido | Quien organiza, Quien se conecta a distancia | Probar | Bajar el parlante de la sala. Si en la mesa hay otra computadora o un teléfono conectado a la reunión, cerrarle el micrófono y el sonido. A los de lejos, pedirles auriculares. Si uno mete ruido, silenciarlo. | Se escucha una sola vez. | Alguien se escucha a sí mismo. | «Sonido». En «Reunión», «Silenciar» al lado del nombre. | El de lejos habla y no se oye repetido. |
| 29. Se corta uno que está lejos | Quien se conecta a distancia, Quien organiza | Trabajo | No cerrar la página: vuelve sola a su lugar. En la calle, apagar la cámara y seguir solo con voz. Si no vuelve, tratar otro tema y dejar el suyo para después. | No se pierde su tema ni su lugar. | Su imagen se congela o desaparece. | Él, el botón de la cámara. Vos, «Tratar» en otro tema. | Vuelve a aparecer en «A distancia». |
| 30. Espera alguien que no invitaste | Quien organiza | Reunión | No admitirlo. Preguntar en la mesa si alguien reenvió el enlace. Si nadie lo conoce, rechazarlo. | Nadie escucha lo que no le toca. | Aparece en la espera un nombre que no está en tu lista. | «Rechazar», en «Reunión». | No está en «A distancia». |
| 31. Se anotó algo mal | Quien toma nota, Quien organiza | Trabajo | Tocar la línea, corregirla y guardar. Si se quitó un acuerdo sin querer, volver atrás. | La minuta dice lo que se acordó de verdad. | Alguien dice «eso no fue lo que dijimos». | La línea y «Guardar». Para lo quitado, «Deshacer». | Se lee en voz alta y nadie corrige. |
| 32. Se empieza más tarde | Quien organiza, Invitado de afuera | Terminar | Avisar en la página en vez de escribirle a cada uno. Al arrancar, sacar el aviso y pasar un tema para la próxima. | El cliente no se queda mirando una pantalla vacía. | La reunión anterior se alargó o falta quien decide. | «Un aviso para todos» y «Mostrarlo en la página». Después, «Sacarlo». | El aviso se lee arriba en la página, en tu teléfono. |
| 33. Se cae internet en la sala | Quien organiza, Quien toma nota | Trabajo | Seguir con los de la mesa: los temas, lo que se anota y la grabación no dependen de internet. Compartir los datos de un teléfono y, si tarda, llamar por teléfono a los de lejos y poner el altavoz. | La reunión no se corta ni se pierde lo acordado. | Todos los de «A distancia» se congelan a la vez. | Nada en el programa: seguí anotando. | Lo que anotás sigue apareciendo en la lista, y al volver internet los de lejos entran con el mismo enlace. |
| 34. No alcanza el tiempo | Quien organiza | Trabajo | Decir en voz alta qué tema no entra. Anotarlo como sin resolver, con quién lo trae la próxima vez, y usar los últimos cinco minutos para repasar. | Se termina a hora y el tema no se pierde. | «Termina a las…» se pasó de la hora prometida. | «Sin resolver» y «Anotar». | El tema está en «Lo que se acuerda» como «Sin resolver». «Preparar la próxima» lo vuelve a traer. |
| 35. Salió en vivo sin querer | Quien organiza | Salir en vivo | Terminar la transmisión enseguida, no solo poner la placa. Después, entrar a la plataforma y borrar o poner en privado lo que quedó. Avisar a los que estaban. | Deja de verse afuera. | Alguien ve la reunión en internet, o arriba dice «En vivo» y nadie lo decidió. | «Terminar la transmisión», en «Transmitir», y «Terminar». | El enlace del vivo, abierto en otro teléfono, ya no muestra la reunión. |

### Cierre

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 36. Leer lo acordado antes de levantarse | Quien toma nota, Quien organiza, Quien se conecta a distancia | Trabajo | En los últimos cinco minutos, leer cada tarea con su nombre y su fecha. Cada uno dice «sí» o la corrige ahí. | Nadie se va sin saber quién hace qué. | La lista «Lo que se acuerda». | No queda ningún «sin completar» arriba de la lista. |
| 37. Terminar | Quien organiza | Trabajo | Agradecer, cerrar el último tema y terminar. La grabación se corta y se abre la minuta. | La grabación guardada y la minuta a la vista. | «Cerrar el tema» y después «Terminar». | El botón vuelve a decir «Grabar». |
| 38. Mandar la minuta antes de salir de la sala | Quien toma nota, Quien organiza | Terminar | Completar lo que falte y mandarla en caliente: a todos la entera y, a cada uno, lo suyo. | A cada uno le llega lo que le toca, con su fecha. | «Copiar la minuta» o «Escribir el correo». Abajo, «Correo» en cada persona. | No aparece el recuadro «Antes de mandarla, completá…». El correo está en tus enviados. |
| 39. Solo si se transmite: cortar antes de seguir hablando | Quien organiza | Salir en vivo | Despedirse, poner la placa, cerrar los micrófonos, esperar quince segundos y terminar. Recién entonces seguir conversando. | Nadie de afuera escucha lo que se habla después. | «Poner la placa» y «Terminar». | El teléfono muestra que el vivo terminó. |

### Después

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 40. Ponerse al día en dos minutos | Quien no pudo venir | Terminar | Abrir la página de la reunión y tocar su nombre. Ve lo suyo, lo que se decidió y lo que quedó sin resolver. | Sabe qué le toca sin llamar a nadie. | El enlace de la página, que está en la invitación. Quien organiza lo manda con «Copiar el enlace». | Puede decir su tarea y su fecha. |
| 41. Escuchar solo la parte que hace falta | Quien no pudo venir, Quien organiza | Terminar | Si se grabó, la minuta dice en qué minuto de la grabación se anotó cada cosa. Ir un poco antes de ese minuto. | No hay que mirar una hora de video para entender una decisión. | El minuto entre corchetes, en la minuta. | En ese minuto se está hablando de ese tema. |
| 42. Seguir las tareas | Quien organiza, Quien toma nota | Trabajo | A mitad de semana, abrir la reunión, tildar lo hecho y preguntar por lo que vence. | A la próxima reunión llega solo lo que falta. | El cuadrito de cada tarea. | La página de la reunión muestra tachado lo hecho. |
| 43. Decidir qué se guarda | Quien organiza | Terminar | Acordar quién puede ver la grabación y hasta cuándo se guarda. Una charla con un cliente o de personal no se deja para siempre. | No queda dando vueltas un video que nadie necesita. | La carpeta de grabaciones, en la computadora. | En la carpeta están solo las grabaciones que decidieron guardar. |

**Al final queda:** Una minuta con decisiones, tareas con persona y fecha, y lo que quedó sin resolver, en manos de cada uno. La grabación, solo si todos estuvieron de acuerdo.

**Lo que la ventana todavía no hace:**

- **Mandar un solo enlace:** El programa no manda los correos solo: abre tu programa de correo con el mensaje escrito.
- **Preparar los subtítulos:** Los subtítulos de lo que dicen los que están lejos: hoy salen los de la sala. Mientras tanto, los del navegador de cada uno.
- **Solo si se transmite: decidirlo y avisar:** Crear el vivo desde acá con la cuenta de YouTube, Twitch o Facebook: esta versión no trae esas cuentas.
- **Mandar la minuta antes de salir de la sala:** El envío automático a cada persona: hoy se abre tu programa de correo con cada mensaje escrito.
- **Escuchar solo la parte que hace falta:** Compartir la grabación desde el programa: hoy el archivo queda en tu computadora y lo compartís vos.

## OurSigns: las teles de un lugar, del primer enchufe a todos los días

Que cada televisor muestre lo correcto todo el día sin que nadie esté pendiente. Acá no se sale en vivo: lo que en otros sistemas es transmitir, acá es que las teles se prendan solas, cambien a su hora y avisen si una falla. [El prompt](../../versiones/senaletica/asistente/es/prompt.md).

- **Quien decide:** Pone los precios, arma las listas y mira que todo esté bien, en el local o desde lejos.
- **Quien atiende:** Cambia un precio o avisa que algo se terminó, con el teléfono y con gente esperando.
- **Quien llama los turnos:** Llama al siguiente desde la caja, la recepción o el consultorio.
- **Quien instala:** Conecta los televisores y la computadora. Viene una vez y no tendría que volver.

### Días antes

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 1. Contar las teles y qué va en cada una | Quien decide | Inicio | Recorrer el local y anotar cada televisor, dónde está, quién lo mira y desde qué distancia. Decidir qué muestra cada uno: precios, turnos o avisos. | El lugar creado y una lista de teles. | Elegir «Menú y precios», «Sala de espera» o «Pantallas del lugar» y ponerle el nombre del local. | Arriba, en el trabajo, se lee el nombre del local. |
| 2. Cargar los precios | Quien decide | Carteles | Copiar la lista de la planilla o del mensaje donde ya está y pegarla. No hace falta escribirla de nuevo. | Las listas de precios cargadas una sola vez. | «Pegar una lista», pegar, «Cargarla». Un renglón que empieza con # es el título de una lista. | Cada producto tiene su precio y arriba no dice «Falta completar». |
| 3. Decir a qué hora va cada lista | Quien decide | Carteles | Desayuno de 8 a 12, almuerzo de 12 a 16. Cada tele cambia sola a esa hora, todos los días o solo los que elijas. | El menú cambia solo y nadie tiene que acordarse. | «Título y horario» en la lista: desde, hasta y los días. | La lista que toca tiene la marca «Se ve ahora». |
| 4. Agregar las teles | Quien decide | Pantallas | Una por cada televisor, con el nombre del lugar donde está, y elegir qué muestra. | El programa sabe qué va en cada lado. | «Agregar una tele», escribir dónde está, elegir qué muestra y «Guardar». | Aparece una tarjeta por cada televisor del local. |
| 5. Poner cada tele | Quien instala | Pantallas | En la misma red del local, abrir en el navegador de la tele la dirección corta que da el programa. En el programa aparece que hay una tele esperando: se toca cuál es. Dejar esa página como la de inicio del navegador. Una tele enchufada a la computadora se abre desde el mismo lugar. | Todas las teles andando con un solo programa. | «Ponerla» en la tarjeta de la tele; después, el nombre de la tele en la franja que aparece. | La tarjeta deja de decir «No contesta» y la tele muestra lo suyo, legible desde donde se para el cliente. |
| 6. Preparar los turnos, si se atiende por número | Quien llama los turnos | Trabajo | Agregar cada lugar desde donde se llama. Con la misma letra comparten la cola; con otra, cada uno lleva la suya. | Los turnos listos para llamar. | «Agregar un lugar» en Turnos: el nombre y la letra. | El botón grande de abajo dice «Llamar al siguiente». |
| 7. Emparejar el teléfono de quien atiende | Quien decide, Quien atiende | Preparar | Se escanea un código una sola vez y se le da solo el permiso «oficio»: puede cambiar precios, avisos y turnos, y nada más. Guardar la página en la pantalla de inicio del teléfono. | Se cambia un precio sin ir hasta la computadora. | «Emparejar un teléfono», escanear con el teléfono y «Aprobar» ahí mismo. | El teléfono dice «Conectado» y muestra las listas del local. |
| 8. Que todo se prenda solo | Quien instala | Preparar | Dejar el programa para que se abra al prender la computadora. Lo que el programa no puede hacer es del equipo: que la computadora se encienda cuando vuelve la luz y que entre sin pedir la clave. | A la mañana nadie tiene que abrir nada. | «Prenderlo» en «Que el programa se abra solo al prender la computadora». | El punto queda con una tilde. |
| 9. Probar un corte de luz antes de irse | Quien instala | Preparar | Cortar la luz del local, volver a darla y no tocar nada. Es la única prueba que dice la verdad. | Quien instala no tiene que volver. | Nada: la llave de la luz. Después, mirar «Puesta en marcha». | A los pocos minutos todas las teles muestran lo suyo y «Todas las teles andando» tiene una tilde. |
| 10. Imprimir el código de la carta, si se usa | Quien decide | Códigos QR | El cliente ve los mismos precios que la tele, en su teléfono. Hace falta el acceso desde internet, con una dirección fija: con una que cambia, el papel impreso deja de andar. | La carta en la mesa, siempre al día. | Armar el código con la dirección de la carta y probarlo con un teléfono que no esté en la red del local. | El teléfono abre la carta y los precios son los de hoy. |

### Antes de abrir

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 11. Mirar que todas anden | Quien atiende | Trabajo | Al abrir no hay que prender nada en el programa. Alcanza con una mirada a las teles o al teléfono. | El local abre con las teles bien. | «Teles», en la computadora o en el teléfono. | Todas dicen qué muestran y ninguna «No contesta». |
| 12. Repasar lo que falta hoy | Quien atiende | Trabajo | Marcar lo que no va a haber. Lo que se terminó ayer ya volvió solo. | Nadie pide algo que no hay. | «Se terminó» en cada producto que hoy no está. | En la tele figura agotado, sin precio. |
| 13. Probar el sonido de los turnos | Quien llama los turnos | Trabajo | Muchos televisores no dejan sonar nada hasta que alguien los toca una vez: si la tele muestra el botón del sonido, apretarlo con el control remoto. Después, llamar un número de prueba. | Se escucha cada llamado. | «Llamar un número», escribir uno, «Llamar». Al final, «Empezar de nuevo desde 1». | Suena dos veces y el número se ve grande desde la última silla. |

### Durante el día

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 14. Cambiar un precio | Quien atiende | Trabajo | Con el teléfono, tocar el producto y escribir solo el número: sale con el mismo signo y los mismos puntos que los demás. | El mismo precio en todas las teles y en la carta. | El producto, el precio nuevo, «Cambiar el precio». En la computadora, escribirlo en la lista y Enter. | En unos segundos la tele tiene el precio nuevo. Si no era ese, «Deshacer». |
| 15. Avisar que algo se terminó | Quien atiende | Trabajo | Queda agotado hasta mañana y vuelve solo. Si llega más mercadería, se marca que ya hay. | El cliente lo ve antes de pedirlo. | El producto y «Se terminó por hoy». | En la tele aparece tachado y dice «Agotado». |
| 16. Cambiar todos los precios juntos | Quien decide | Trabajo | Poner el porcentaje y cómo redondear, y leer la lista de antes y después. Hasta que no se confirma, no cambia nada. | Un aumento sin errores en un minuto. | «Cambiar todos», «Ver cómo quedan», leer, «Cambiarlos». | La lista tiene los precios nuevos. Los que no son un número, como «2x1», quedaron igual y el programa los nombra. |
| 17. Poner un aviso | Quien atiende | Trabajo | Pocas palabras y hasta cuándo queda. Uno urgente ocupa toda la pantalla; los demás van abajo, sin tapar los precios. | El aviso se va solo y no queda uno viejo. | «Escribir un aviso», elegir «Se saca solo», «Mostrarlo». | Se lee en todas las teles, y en la lista dice cuándo se saca. |
| 18. Llamar al siguiente | Quien llama los turnos | Trabajo | Elegir una vez desde dónde se llama y después usar siempre el mismo botón. En la pantalla van números, nunca nombres. | Cada persona sabe cuándo y a dónde. | «Llamar al siguiente». Si no vino, «Otra vez». | Suena y la tele muestra el número y a dónde ir. |
| 19. Dejar que el menú cambie solo | Quien decide | Trabajo | A la hora que se dijo, el desayuno se va y aparece el almuerzo. Lo hace cada tele con su reloj, aunque la computadora esté apagada en ese momento. | La carta correcta a cada hora. | Nada. | La lista de esta hora tiene la marca «Se ve ahora». |
| 20. Mostrar un partido o un vivo de YouTube en una tele | Quien decide | Pantallas | Este sistema no transmite: muestra. Si se quiere ver un vivo de YouTube en una tele, se pega su enlace en esa tele y las demás siguen con los precios. Hace falta internet, y arranca sin sonido. Un vivo de Twitch o de Facebook no se puede poner así. | El partido en el salón y los precios en la caja. | «Qué muestra», «Un video o un vivo de YouTube», pegar el enlace, «Guardar». | La tele muestra el vivo. Al terminar, volver a elegir «Las listas de precios». |

### Si algo falla

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué se ve | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|---|
| 21. Una tele dejó de contestar | Quien atiende | Trabajo | Mirar si está prendida, si tiene la red del local y si está abierta su página. Las demás no se tocan. | La tele vuelve sin afectar a las otras. | El programa avisa que una tele dejó de contestar, o el teléfono muestra la franja roja. | «Teles» para ver cuál es y desde cuándo. Si perdió su página, «Ponerla». | La tarjeta vuelve a decir qué muestra. |
| 22. Se cortó internet | Quien decide | Trabajo | Las teles que abren su página por la red del local siguen igual y los precios se pueden cambiar. No andan la carta desde afuera, un vivo de YouTube ni un Chromecast. | Se sigue atendiendo como siempre. | No abre ninguna página en el teléfono, o se corta el vivo de una tele. | Nada en las teles. La que mostraba un vivo vuelve sola a los precios. | Las teles siguen con sus listas. |
| 23. Se apagó la computadora o se cortó la red del local | Quien decide | Trabajo | Cada tele sigue con lo último que recibió y cambia las listas a su hora. Lo que no llega son los cambios nuevos y los turnos. | El cliente no ve una pantalla en negro. | En una esquina de la tele dice «Sin conexión desde las…». | Prender la computadora. Si se cortó la luz, esperar: vuelve sola si se dejó preparada. | Se va la nota chica de la esquina de la tele. |
| 24. Salió un precio equivocado | Quien atiende | Trabajo | Volver atrás enseguida y recién después escribir el correcto. | El error dura segundos. | Un cliente señala un precio, o la tele muestra uno que no es. | «Deshacer». Se pueden deshacer los últimos 30 cambios. | La tele vuelve a tener el precio de antes. |
| 25. Se llamó un número de más | Quien llama los turnos | Trabajo | El que se salteó vuelve a ser el próximo. | Nadie pierde su lugar. | Se tocó dos veces, o se llamó desde el lugar equivocado. | «Uno atrás». | La tele muestra el número anterior. |
| 26. Se perdió el teléfono o se fue un empleado | Quien decide | Preparar | Quitarle el permiso en la computadora. Desde ese momento no puede cambiar nada. | Solo cambia precios quien corresponde. | Falta un teléfono emparejado, o alguien dejó de trabajar ahí. | «Ver los emparejados» y quitar ese. | En el teléfono dice que ya no está habilitado. |
| 27. El vivo de YouTube no se ve en la tele | Quien decide | Pantallas | Algunos partidos y canales no dejan verse fuera de YouTube, y eso no se arregla desde acá. Probar el mismo vivo de otro canal o abrir la aplicación de YouTube de la tele. | La tele no queda con un error a la vista. | En la tele aparece «Video no disponible». | «Qué muestra» y otro enlace; o volver a «Las listas de precios». | La tele muestra el vivo o los precios, no un cartel de error. |

### Al cerrar

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 28. Cerrar el local | Quien atiende | Trabajo | Fuera de hora, la tele muestra el nombre del local y a qué hora vuelve. Se pueden apagar o dejar. Los avisos del día y los agotados se van solos, y los turnos empiezan de nuevo mañana. | Mañana abre bien sin que nadie prepare nada. | Nada en el programa. La computadora se deja prendida, o se apaga si está preparada para volver sola. | La tele muestra desde qué hora se atiende mañana. |
| 29. Dejar programado lo de mañana | Quien decide | Trabajo | Un precio que cambia mañana a las 8 o un aviso para el feriado se dejan hoy. Cada tele lo cumple a esa hora. | El cambio sale a la hora, sin madrugar. | «⋯», «Otro precio desde…», el precio, el día y la hora. En los avisos, «Desde el día». | Abajo del producto dice a cuánto pasa y cuándo. |

### Después

| Paso | Quién | Pantalla | Qué se hace | Qué queda | Qué toca | Cómo sabe que salió bien |
|---|---|---|---|---|---|---|
| 30. Repasar una vez por semana | Quien decide | Preparar | Pararse donde se para el cliente y leer cada tele. Sacar lo que ya no se vende y mirar «Puesta en marcha». | Las teles siguen diciendo la verdad. | «Puesta en marcha» y las listas. | Todos los puntos tienen una tilde y ningún precio es viejo. |
| 31. Cambiar la carta de temporada | Quien decide | Carteles | Pegar la lista nueva con su título. Los productos que ya estaban cambian de precio y no se repiten; los que salen, se quitan. | Una carta nueva sin empezar de cero. | «Pegar una lista»; en la vieja, «Título y horario» y «Quitar esta lista y sus productos». | La tele muestra la carta nueva y no quedó nada de la anterior. |
| 32. Llevar varios locales desde casa | Quien decide | Trabajo | Cada local tiene su computadora y anda solo aunque se corte internet. Desde casa se abre el mostrador de cada uno en el teléfono, con el acceso desde internet prendido. | Los cuatro locales al día sin viajar. | El mostrador de cada local: precios, avisos y teles. | Cada mostrador muestra arriba el nombre de su local y si alguna tele no contesta. |

**Al final queda:** Cada precio, aviso o turno se cambia una vez, en segundos, y se ve en todas las teles.

**Lo que la ventana todavía no hace:**

- **Llevar varios locales desde casa:** Un cambio que se haga una vez y llegue a todos los locales: hoy se repite en cada uno.
