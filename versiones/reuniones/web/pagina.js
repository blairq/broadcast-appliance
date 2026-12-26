// La página de OurMeet: la hoja de la reunión. Antes dice qué se va a tratar y qué leer; durante,
// el tema de ahora y lo que ya se acordó; después, qué se decidió y quién quedó con qué.
// Los datos son los acuerdos del programa (e.oficio, tipo «acuerdos»).
"use strict";
(function () {
  const { h, t, llenar, dia, mayuscula, hoy, guardado, guardar, ficha, alCalendario, repintar, reloj, documentos } = Oficio;
  const limpio = (s) => String(s || "").replace(/[‹›]/g, "").trim();
  const datosDe = (e) => (e.oficio || {}).datos || {};
  // Una reunión no siempre sale al aire ni corre un guion: si se está tratando un tema, está en curso.
  const tratando = (d) => (d.temas || []).some((x) => x.estado === "actual");
  // Un tema que quedó abierto de un ensayo, días antes, no cuenta.
  const falta = (e) => (e.inicioMs || 0) - BAEvento.ahora() > 3 * 3600000;
  const enCurso = (e, d) => e.estado === "en_vivo" || e.estado === "pausa" || (e.estado !== "terminado" && tratando(d) && !falta(e));
  const igual = (a, b) => limpio(a).toLocaleLowerCase() === limpio(b).toLocaleLowerCase();

  /// La hora del evento, «10:15», en su huso.
  function hora(e, ms) {
    try { return new Intl.DateTimeFormat("en-GB", { timeZone: e.huso || undefined, hour: "2-digit", minute: "2-digit" }).format(new Date(ms)); }
    catch (err) { return ""; }
  }

  // --- Los temas, con la hora en que empieza cada uno ----------------------------------------------
  function temasDe(e, d) {
    const l = (d.temas || []).map((x) => ({ id: x.id, titulo: limpio(x.titulo), quien: limpio(x.quien), minutos: +x.minutos || 0, estado: x.estado, empezoMs: +x.empezoMs || 0 }));
    // La hora de cada uno sale de sumar minutos: si a alguno le faltan, de ahí en más no se inventa.
    // En curso se cuenta desde el tema de ahora; si se pasó de su tiempo, lo que sigue se corre.
    const i = l.findIndex((x) => x.estado === "actual");
    let desde = i < 0 && e.estado === "proximo" && l.every((x) => x.estado === "pendiente") ? e.inicioMs || 0 : 0;
    l.forEach((x, k) => {
      if (k === i) { desde = x.empezoMs && x.minutos ? Math.max(x.empezoMs + x.minutos * 60000, BAEvento.ahora()) : 0; return; }
      if (i >= 0 && k < i) return;
      if (x.estado === "hecho") return;
      x.aLas = desde;
      desde = desde && x.minutos ? desde + x.minutos * 60000 : 0;
    });
    return l.filter((x) => x.titulo);
  }
  const minutos = (n) => llenar(t("%1 min"), n);

  function temas(e, d) {
    const l = temasDe(e, d);
    if (!l.length) return null;
    const total = l.reduce((a, x) => a + x.minutos, 0);
    return [
      h("ol.temas", l.map((x) => h("li." + (x.estado || "pendiente"), { "aria-current": x.estado === "actual" ? "step" : null },
        h("span.tema-hora", x.estado === "hecho" ? t("Tratado") : x.estado === "actual" ? t("Ahora") : x.aLas ? hora(e, x.aLas) : ""),
        h("div", h("b", x.titulo), (x.quien || x.minutos > 0) && h("span", [x.quien, x.minutos ? minutos(x.minutos) : "", x.estado === "a_medias" ? t("quedó a medias") : ""].filter(Boolean).join(", ")))))),
      e.estado === "proximo" && total > 0 && l.every((x) => x.minutos) && h("p.temas-total", llenar(t("En total, %1."), minutos(total))),
    ];
  }

  // --- Arriba --------------------------------------------------------------------------------------
  function graba(e) {
    const a = e.aire || {};
    const x = a.grabando && a.transmitiendo ? t("Se graba y sale en vivo") : a.grabando ? t("Se está grabando") : a.transmitiendo ? t("Se está transmitiendo en vivo") : "";
    return x ? h("p.graba", { role: "status" }, x) : null;
  }
  function cabeza(e) {
    const d = e.fecha ? (e.fecha === hoy(e) ? t("Hoy") : mayuscula(dia(e.fecha))) : "";
    const x = [d, e.estado !== "terminado" && e.inicioMs ? hora(e, e.inicioMs) : ""].filter(Boolean).join(", ");
    return [x && h("p.cuando", x), e.bajada && h("p.bajada", limpio(e.bajada))];
  }
  function botones(e, d) {
    if (e.estado === "terminado") return null;
    const total = temasDe(e, d).reduce((a, x) => a + x.minutos, 0);
    // Quien abrió la página con su clave ya es un invitado: entra con un toque, con el PIN puesto.
    const entrada = /^#[\w%=&.~-]+$/.test(d.entrada || "") ? d.entrada : "";
    const sala = "/invitados/" + entrada;
    return [
      e.invitados !== false && h("a.boton", { href: sala }, t("Entrar a la reunión")),
      !enCurso(e, d) && alCalendario(e, { titulo: limpio(e.nombre), dia: e.fecha, hora: e.inicioMs ? hora(e, e.inicioMs) : "", minutos: total, lugar: limpio((e.info || {}).lugar),
        // El de la página lleva su clave: es el calendario de alguien que ya la tiene.
        detalle: [location.hash.startsWith("#k=") ? t("Los temas y los documentos:") + " " + location.href : "",
          e.invitados !== false ? t("Para entrar, tocá este enlace. Se abre en el navegador, no hay que instalar nada:") : ""].filter(Boolean).join("\n"), enlace: e.invitados !== false ? location.origin + sala : "" }, t("Agendar la reunión")),
      e.invitados !== false && h("p.nota", entrada ? t("Se entra desde el navegador, sin instalar nada.") : t("Se entra desde el navegador, sin instalar nada. El PIN está en la invitación.")),
    ];
  }
  function ahora(e, d) {
    if (!enCurso(e, d)) return null;
    const l = temasDe(e, d), i = l.findIndex((x) => x.estado === "actual");
    if (e.estado === "pausa") return [h("p", t("En pausa")), h("strong", t("Ya volvemos"))];
    if (i < 0) return null;
    const x = l[i], sigue = l.slice(i + 1).find((y) => y.estado !== "hecho");
    const fin = x.empezoMs && x.minutos ? x.empezoMs + x.minutos * 60000 : 0;
    return [h("p", t("Ahora")), h("strong", { "aria-live": "polite" }, x.titulo), x.quien && h("p", x.quien),
      fin > 0 && h("p.queda", fin > BAEvento.ahora() ? t("Quedan") + " " : "", reloj(fin, t("Se pasó del tiempo"))),
      sigue && h("p.sigue", llenar(t("Sigue: %1"), sigue.titulo))];
  }

  // --- Lo que quedó --------------------------------------------------------------------------------
  const tareasDe = (d) => (d.tareas || []).map((x) => Object.assign({}, x, { texto: limpio(x.texto), quien: limpio(x.quien) })).filter((x) => x.texto);
  const vencida = (e, x) => !x.hecha && x.vence && x.vence < hoy(e);
  function plazo(e, x) {
    if (x.hecha) return t("Hecha");
    if (!x.vence) return t("Sin fecha");
    if (vencida(e, x)) return llenar(t("Venció el %1"), dia(x.vence, true));
    return x.vence === hoy(e) ? t("Para hoy") : llenar(t("Para el %1"), dia(x.vence, true));
  }
  function tarea(e, x, agendar) {
    return h("li" + (x.hecha ? ".hecha" : vencida(e, x) ? ".vencida" : ""), h("div", h("b", x.texto), h("span", plazo(e, x))),
      agendar && !x.hecha && x.vence >= hoy(e) && alCalendario(e, { titulo: x.texto, dia: x.vence, detalle: limpio(e.nombre) }));
  }
  /// [[nombre, tareas]], por orden alfabético; lo que no tiene dueño, primero: es lo que se pierde.
  function porPersona(d) {
    const m = new Map();
    for (const x of tareasDe(d)) {
      const k = x.quien.toLocaleLowerCase();
      if (!m.has(k)) m.set(k, [x.quien, []]);
      m.get(k)[1].push(x);
    }
    const orden = (l) => l.sort((a, b) => !!a.hecha - !!b.hecha || (a.vence || "9").localeCompare(b.vence || "9"));
    return [...m.values()].map(([q, l]) => [q, orden(l)]).sort((a, b) => !!a[0] - !!b[0] || a[0].localeCompare(b[0]));
  }
  const tareas = (e, d) => porPersona(d).map(([q, l]) => h("div.persona" + (q ? "" : ".sin-dueno"), h("h3", q || t("Falta decidir quién")), h("ul.lista-tareas", l.map((x) => tarea(e, x)))));

  const decisionesDe = (d) => (d.decisiones || []).map((x) => ({ texto: limpio(x.texto), tema: limpio(x.temaTitulo || ((d.temas || []).find((y) => y.id === x.tema) || {}).titulo) })).filter((x) => x.texto);
  function decisiones(e, d) {
    const l = decisionesDe(d);
    return l.length ? h("ol.decisiones", l.map((x) => h("li", h("b", x.texto), x.tema && h("span", x.tema)))) : null;
  }
  const abiertosDe = (d) => (d.abiertos || []).filter((x) => limpio(x.texto)).map((x) => limpio(x.texto) + (limpio(x.quien) ? " (" + llenar(t("lo trae %1"), limpio(x.quien)) + ")" : ""));
  const notasDe = (d) => (d.notas || []).map((x) => limpio(x.texto)).filter(Boolean);
  function notas(e, d) {
    const l = notasDe(d);
    return l.length ? h("ul.abiertos", l.map((x) => h("li", x))) : null;
  }
  /// Las reuniones de antes, si quien organiza eligió mostrarlas.
  function anteriores(e, d) {
    const l = (d.anteriores || []).filter((x) => (x.decisiones || []).length || (x.abiertos || []).length);
    return l.length ? l.map((x) => h("details.anterior", h("summary", [x.dia ? mayuscula(dia(x.dia, true)) : "", limpio(x.titulo)].filter(Boolean).join(", ")),
      (x.decisiones || []).length > 0 && [h("h3", t("Qué se decidió")), h("ul.abiertos", x.decisiones.map((y) => h("li", limpio(y))))],
      (x.abiertos || []).length > 0 && [h("h3", t("Quedó sin resolver")), h("ul.abiertos", x.abiertos.map((y) => h("li", limpio(y))))])) : null;
  }
  /// Terminó y no se anotó nada: se dice, en lugar de dejar la hoja en blanco.
  function vacia(e, d) {
    if (e.estado !== "terminado" || tareasDe(d).length || decisionesDe(d).length || abiertosDe(d).length || notasDe(d).length) return null;
    return h("p", t("La reunión terminó y todavía no hay nada anotado. Si falta algo, preguntale a quien te invitó."));
  }
  function abiertos(e, d) {
    const l = abiertosDe(d);
    return l.length ? h("ul.abiertos", l.map((x) => h("li", x))) : null;
  }

  // --- Lo tuyo: cada uno toca su nombre y ve lo que le quedó. Se guarda en su celular, no en la sala --
  let yo = null;
  function tuyo(e, d) {
    const nombres = [];
    for (const q of [...tareasDe(d), ...temasDe(e, d)].map((x) => x.quien)) if (q && !nombres.some((n) => igual(n, q))) nombres.push(q);
    if (!nombres.length) return null;
    if (yo === null) yo = guardado(e, "yo", "");
    const elegir = (q) => () => { yo = q; guardar(e, "yo", yo); repintar(); };
    if (!nombres.some((n) => igual(n, yo))) return [h("p", t("Tocá tu nombre y ves solo lo que te toca.")),
      h("div.nombres", nombres.sort((a, b) => a.localeCompare(b)).map((q) => h("button.boton.segundo", { type: "button", "data-foco": "yo-" + q, al: { click: elegir(q) } }, q)))];
    const mias = tareasDe(d).filter((x) => igual(x.quien, yo)).sort((a, b) => !!a.hecha - !!b.hecha || (a.vence || "9").localeCompare(b.vence || "9"));
    const temasMios = e.estado === "terminado" ? [] : temasDe(e, d).filter((x) => igual(x.quien, yo) && x.estado !== "hecho");
    const faltan = mias.filter((x) => !x.hecha).length;
    return [
      h("p.quien-soy", h("span", faltan > 1 ? llenar(t("%1, tenés %2 tareas."), yo, faltan) : faltan ? llenar(t("%1, tenés una tarea."), yo) : llenar(t("%1, no te quedó ninguna tarea pendiente."), yo)),
        h("button.enlace-boton", { type: "button", "data-foco": "yo", al: { click: elegir("") } }, t("No soy yo"))),
      mias.length > 0 && h("ul.lista-tareas", mias.map((x) => tarea(e, x, true))),
      temasMios.length > 0 && h("p.te-toca", llenar(t("Te toca presentar: %1."), temasMios.map((x) => x.titulo + (x.aLas ? " (" + hora(e, x.aLas) + ")" : "")).join("; "))),
    ];
  }

  // --- El resumen para pegar en un correo o en un chat ------------------------------------------------
  function resumen(e, d) {
    const l = [limpio(e.nombre) + (e.fecha ? " – " + dia(e.fecha) : "")];
    const parte = (titulo, x) => { if (x.length) l.push("", titulo, ...x.map((y) => "- " + y)); };
    parte(t("Qué se decidió"), decisionesDe(d).map((x) => x.texto));
    parte(t("Quién hace qué"), porPersona(d).flatMap(([q, m]) => m.map((x) => (q || t("Falta decidir quién")) + ": " + x.texto + " (" + plazo(e, x) + ")")));
    parte(t("Quedó sin resolver"), abiertosDe(d));
    parte(t("Notas"), notasDe(d));
    return l.join("\n");
  }
  function copiar(e, d) {
    const b = h("button.boton.segundo", { type: "button", "data-foco": "copiar", al: { click: async () => {
      try { await navigator.clipboard.writeText(resumen(BAEvento.estado(), datosDe(BAEvento.estado()))); b.textContent = t("Copiado"); }
      catch (err) { b.textContent = t("No se pudo copiar"); }
      setTimeout(() => { b.textContent = t("Copiar el resumen"); }, 2500);
    } } }, t("Copiar el resumen"));
    return b;
  }

  Oficio.pagina({
    graba, cabeza, botones, ahora, tuyo, decisiones, copiar, tareas, abiertos, notas, temas, anteriores, vacia,
    documentos: (e) => documentos(e.documentos || []),
    proxima: ficha.proximos, lugar: ficha.lugar,
  }, (e) => {
    const cerrada = e.conClave && !e.abierta;
    document.title = cerrada || !e.nombre ? t("Reunión privada") : limpio(e.nombre);
  });
})();
