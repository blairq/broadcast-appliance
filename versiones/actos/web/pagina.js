// La página de OurCeremony: la invitación, el vivo, cuánto falta para tu egresado y su minuto después.
// Los datos son los del llamado de nombres del programa (e.oficio, tipo «nombres»).
"use strict";
(function () {
  const { h, t, llenar, dia, hoy, mayuscula, guardado, guardar, ficha, alCalendario, repintar, reloj, instante, idioma } = Oficio;
  const limpio = (s) => String(s || "").replace(/[‹›]/g, "").trim();
  const grupos = (d) => (d.grupos || []).map((g) => Object.assign({}, g, { personas: g.personas || [] }));
  const personas = (d) => grupos(d).flatMap((g) => g.personas.map((p) => Object.assign({ grupo: limpio(g.titulo) }, p)));
  const conNombre = (d) => personas(d).filter((p) => p.nombre);
  /// Dos que se leen igual («Juan P.») se distinguen por su número en la lista.
  const llamarlo = (p, nombre) => limpio(nombre) + (p.n > 0 ? " " + llenar(t("(n.º %1)"), p.n) : "");

  // --- La invitación ------------------------------------------------------------------------
  const comienzo = (e) => e.inicioMs || instante(e.fecha, e.inicio, e.huso);
  /// La hora de quien mira, si no es la del lugar: el abuelo que está en otro país.
  function enTuHora(e) {
    const ms = comienzo(e);
    if (!ms || !e.huso) return null;
    const f = (huso) => new Intl.DateTimeFormat(idioma(), Object.assign({ weekday: "long", hour: "2-digit", minute: "2-digit", hourCycle: "h23" }, huso ? { timeZone: huso } : {})).format(new Date(ms));
    try { return f("") === f(e.huso) ? null : h("p.tu-hora", llenar(t("Donde estás: %1"), f(""))); } catch (err) { return null; }
  }
  function cuando(e) {
    const ms = comienzo(e), i = e.info || {}, falta = ms - BAEvento.ahora();
    const fecha = e.fecha && h("p.fecha", mayuscula(dia(e.fecha)) + (e.inicio ? ", " + e.inicio : ""));
    if (e.estado === "terminado") return [fecha, h("p.falta", t("El acto terminó. Gracias por acompañarnos."))];
    if (e.estado !== "proximo") return [h("p.falta.ahora", t("Está pasando ahora"))];
    return [fecha, i.lugar && h("p.donde", limpio(i.lugar)), enTuHora(e),
      ms && falta > 0 && falta < 86400000 * 2 && h("p.falta", t("Falta") + " ", reloj(ms, "0:00")),
      e.fecha && e.fecha >= hoy(e) && h("p.agendar", alCalendario(e, { titulo: limpio(e.nombre), dia: e.fecha, hora: e.inicio, minutos: 120, lugar: limpio(i.lugar), detalle: window.top === window ? window.location.href : "" }, t("Agregar a mi calendario")))];
  }

  // --- Tu egresado ----------------------------------------------------------------------------
  // Quién es queda en el celular de cada familia. También puede venir en su enlace (#p=…), que
  // anda aunque la escuela no publique ningún nombre.
  const delEnlace = (() => {
    for (const w of [window, window.parent]) {
      try { const m = /[#&]p=(p\d+)/.exec(w.location.hash); if (m) return m[1]; } catch (err) { /* el marco es de otro origen */ }
    }
    return "";
  })();
  let elegido = null, sonido = null, avisado = "";
  const elegir = (e, id) => { elegido = id; avisado = ""; guardar(e, "egresado", id); repintar(); };

  function campana() {
    if (!sonido) return;
    [0, 0.35, 0.7].forEach((s, i) => {
      const o = sonido.createOscillator(), v = sonido.createGain(), en = sonido.currentTime + s;
      o.frequency.value = [523, 659, 784][i];
      v.gain.setValueAtTime(0.0001, en);
      v.gain.exponentialRampToValueAtTime(0.35, en + 0.03);
      v.gain.exponentialRampToValueAtTime(0.0001, en + 0.9);
      o.connect(v).connect(sonido.destination);
      o.start(en); o.stop(en + 1);
    });
  }
  function botonSonido() {
    const C = window.AudioContext || window.webkitAudioContext;
    if (!C) return null;
    if (sonido) return h("p.nota", t("Suena cuando falten tres y cuando suba. No cierres esta página."));
    return h("button.boton", { type: "button", "data-foco": "sonido", al: { click: () => { sonido = new C(); campana(); repintar(); } } }, t("Avisarme con un sonido"));
  }
  const alMinuto = (d, p) => {
    const v = d.video || "";
    if (!(p.seg >= 0) || !v) return "";
    return /youtu/.test(v) ? v + (v.includes("?") ? "&" : "?") + "t=" + p.seg + "s" : v;
  };
  function espera(d, p) {
    const min = Math.round((p.faltan - 1) * (d.segundosPorNombre || 40) / 60);
    return min < 1 ? t("Menos de un minuto") : t("%n minuto, más o menos", { n: min });
  }
  function tuyo(e, d) {
    const todos = personas(d);
    if (!todos.length) return null;
    if (elegido === null) elegido = delEnlace || guardado(e, "egresado", "");
    const p = todos.find((x) => x.id === elegido);
    if (!p) {
      const fin = e.estado === "terminado", l = conNombre(d).filter((x) => !fin || alMinuto(d, x));
      if (!l.length) return e.estado === "en_vivo" || e.estado === "pausa" ? h("p.van", llenar(t("Van %1 de %2 egresados."), d.van || 0, d.total || todos.length)) : null;
      const por = {};
      for (const x of l) (por[x.grupo] = por[x.grupo] || []).push(x);
      return [h("label.elegir", h("span", fin ? t("Elegí un nombre y te llevamos a su momento.") : t("¿A quién venís a ver? Te decimos cuánto falta.")),
        h("select", { "data-foco": "elegir", al: { change: (ev) => elegir(e, ev.target.value) } }, h("option", { value: "" }, t("Elegí su nombre")),
          Object.keys(por).map((g) => h("optgroup", { label: g || t("Egresados") }, por[g].map((x) => h("option", { value: x.id }, llamarlo(x, x.nombre)))))))];
    }
    const nombre = llamarlo(p, p.nombre) || t("Tu egresado");
    const quien = [h("p.quien", nombre), [p.grupo, limpio(p.mencion)].filter(Boolean).length ? h("p.de-donde", [p.grupo, limpio(p.mencion)].filter(Boolean).join(", ")) : null];
    const otro = conNombre(d).length ? h("button.enlace-boton", { type: "button", "data-foco": "otro", al: { click: () => elegir(e, "") } }, t("Elegir a otra persona")) : null;
    const ver = alMinuto(d, p);
    if (d.actual === p.id) return h("div.turno.ahora", quien, h("p.grande", t("¡Es ahora!")), h("p.nota", t("El video llega unos segundos después: no lo cierres.")));
    if (p.estado === "llamado") return h("div.turno", quien, h("p", ver || !(p.seg >= 0) ? t("Ya recibió su diploma.") : t("Ya recibió su diploma. Cuando esté el video, acá vas a encontrar su minuto.")),
      ver && h("a.boton", { href: ver }, t("Ver su momento")), otro);
    if (e.estado === "terminado") return h("div.turno", quien, otro);
    if (e.estado === "proximo" || !d.van) return h("div.turno", quien, h("p", t("Cuando empiece la entrega, acá vas a ver cuánto falta.")), e.estado !== "proximo" && botonSonido(), otro);
    // Sin lugar en la fila (no se lo nombró y no se sabe cuándo): ni «próximo» ni campana. No se dice por qué.
    if (!(p.faltan > 0)) return h("div.turno", quien, h("p", t("Todavía no se lo nombró.")), otro);
    return h("div.turno" + (p.faltan <= 3 ? ".cerca" : ""), quien,
      h("p.grande", p.faltan === 1 ? t("Es el próximo nombre") : t("Falta %n nombre", { n: p.faltan })),
      p.faltan > 1 && h("p.minutos", espera(d, p)), botonSonido(), otro);
  }
  /// La campana y el título de la pestaña: para quien dejó la página atrás.
  let titulo = "";
  function avisar(e, d) {
    titulo = titulo || document.title;
    const p = personas(d).find((x) => x.id === elegido);
    const vivo = (e.estado === "en_vivo" || e.estado === "pausa") && p;
    const paso = !vivo ? "" : d.actual === p.id ? "ahora" : p.estado !== "llamado" && d.van && p.faltan > 0 && p.faltan <= 3 ? "cerca" : "";
    document.title = paso === "ahora" ? t("¡Es ahora!") : paso === "cerca" ? t("Falta muy poco") : titulo;
    if (paso && paso !== avisado) campana();
    avisado = paso;
  }

  // --- El programa y los egresados ----------------------------------------------------------------
  function programa(e) {
    const l = e.secciones || [];
    if (l.length < 2) return null;
    const hora = (ms) => { try { return new Intl.DateTimeFormat(idioma(), { timeZone: e.huso || undefined, hour: "2-digit", minute: "2-digit", hourCycle: "h23" }).format(new Date(ms)); } catch (err) { return ""; } };
    const fin = e.estado === "terminado";
    return h("ol.pasos", l.map((s) => {
      const ms = s.inicioRealMs || s.inicioEstimadoMs || s.inicioPrevistoMs, ahora = s.estado === "actual" && !fin && e.estado !== "proximo";
      return h("li" + (ahora ? ".ahora" : s.estado === "hecha" ? ".hecho" : ""), { "aria-current": ahora ? "step" : null },
        h("time", ms ? hora(ms) : ""), h("span", limpio(s.nombre)), ahora && h("b", t("Ahora")));
    }));
  }
  // El mural puede llevar otro tema que la página: los colores salen de tema.css.
  function vestir(caja, tema) {
    if (!caja || caja.dataset.tema === (tema || "igual")) return;
    caja.dataset.tema = tema || "igual";
    caja.removeAttribute("style");
    if (!tema || tema === "igual") return;
    for (const hoja of document.styleSheets) {
      let reglas = [];
      try { reglas = hoja.cssRules; } catch (err) { continue; }
      for (const r of reglas) if ((r.selectorText || "").includes('data-tema="' + tema + '"'))
        for (const k of r.style) if (k.startsWith("--")) caja.style.setProperty(k, r.style.getPropertyValue(k));
    }
  }
  /// Lo que se ve del mural: los mismos nombres que en la escena, con lo que eligió la escuela (p.mural).
  function pared(e, d) {
    const m = d.mural || {}, fin = e.estado === "terminado" || !!m.termino;
    // Se van sumando mientras se entrega. Antes del primero, y al terminar, están todos: quién faltó no se cuenta acá.
    const sumando = m.quienes !== "todos" && !fin && e.estado !== "proximo" && d.van > 0;
    const en = (p) => p.mural === undefined ? p.nombre : p.mural;
    const cursos = grupos(d).filter((g) => !m.grupo || g.id === m.grupo)
      .map((g) => Object.assign(g, { personas: g.personas.filter((p) => en(p) && (!sumando || p.estado === "llamado")).map((p) => Object.assign({}, p, { nombre: llamarlo(p, en(p)) })) }))
      .filter((g) => g.personas.length);
    return { m, cursos, faltan: !sumando && !fin && d.van > 0 };
  }
  function mural(e, d) {
    const { m, cursos } = pared(e, d);
    if (!cursos.length) return null;
    return h("span", limpio(m.titulo) || (m.grupo && limpio(cursos[0].titulo)) || t("Los egresados"));
  }
  function egresados(e, d) {
    const { m, cursos, faltan } = pared(e, d), col = Math.min(6, m.columnas || 0);
    vestir(document.getElementById("egresados"), m.tema);
    if (!cursos.length) return null;
    const recien = (e.estado === "en_vivo" || e.estado === "pausa") && cursos.flatMap((g) => g.personas).find((p) => p.id === d.actual);
    const titulo = (g) => limpio(g.titulo) && !(m.grupo && !limpio(m.titulo)) && h("h3", limpio(g.titulo));
    // En el teléfono la lista es larga: quien está pasando va arriba de todo.
    return [recien && h("p.recien", { "aria-hidden": "true" }, recien.nombre),
      h("div.cursos" + (faltan ? ".faltan" : ""), { style: col ? "--columnas:" + col + ";--minimo:150px" : null }, cursos.map((g) => h("div.curso", titulo(g), h("ul", g.personas.map((p) => {
        const ver = alMinuto(d, p), texto = [h("span.nombre", p.nombre), limpio(p.mencion) && h("small", limpio(p.mencion))];
        return h("li" + (d.actual === p.id ? ".ahora" : p.estado === "llamado" ? ".hecho" : "") + (p.id === elegido ? ".mio" : ""),
          ver ? h("a", { href: ver, "aria-label": llenar(t("Ver el momento de %1"), p.nombre) }, texto, h("b.num", BAEvento.duracion(p.seg))) : h("p", texto));
      })))))];
  }

  Oficio.pagina({
    invita: (e) => { const x = limpio((e.info || {}).presenta || (e.info || {}).detalle); return x ? h("span", x) : null; },
    video: (e) => !(e.vivos || []).length ? null : h("span", e.estado === "terminado" ? t("El video del acto") : t("El acto en vivo")),
    cuando, tuyo, programa, egresados, mural,
    fotos: ficha.fotos, avisos: ficha.avisos, lugar: ficha.lugar, anteriores: ficha.anteriores,
  }, avisar);
})();
