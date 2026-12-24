# {{titulo}} — {{cuerpo}}

**{{evento}}** · {{fecha}} {{hora}}

{{#acta}}
{{.}}
{{/acta}}
{{^acta}}
## Кворум

**{{quorum.estado}}**: присутствуют {{quorum.presentes}}, требуется {{quorum.necesarios}} (членов: {{quorum.miembros}}).

## Повестка дня

{{#puntos.0}}
| № | Вопрос | Статус | Результат |
|---|---|---|---|
{{/puntos.0}}
{{#puntos}}
| {{n}} | {{#expediente}}{{expediente}}: {{/expediente}}{{titulo}} | {{estado}} | {{resultado}} |
{{/puntos}}
{{^puntos}}
Повестка дня не загружена.
{{/puntos}}

## Голосования

{{#votaciones}}
### {{asunto}}

За **{{afirmativos}}**, против **{{negativos}}**, воздержались **{{abstenciones}}** (присутствуют {{presentes}}; {{mayoria}}): **{{resultado}}**.

{{/votaciones}}
{{^votaciones}}
Официальных голосований не загружено.
{{/votaciones}}

## Выступления

{{#palabra}}
- {{nombre}}: {{tiempo}}
{{/palabra}}
{{^palabra}}
Выступления не зарегистрированы.
{{/palabra}}
{{/acta}}

---

_Сформировано {{generado}}._
