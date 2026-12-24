// La página de OurSummit: qué hay ahora en cada sala, el programa con la hora de verdad y, después,
// el video de cada charla. Los datos son los de la agenda del programa (e.oficio, tipo «agenda»).
"use strict";
(function () {
  const { h, t, llenar, dia, mayuscula, hoy, instante, guardado, guardar, ficha, alCalendario, repintar, reloj, idioma } = Oficio;
  const limpio = (s) => String(s || "").replace(/[‹›]/g, "");
  const vacia = (c) => c.tipo === "pausa";
  const minutos = (n) => llenar(t("%1 min"), n);

  // --- Lo que elige cada persona: queda en su celular ---------------------------------------------
  let elegidas = null, verDia = "", verSala = "", soloMias = false, miHora = false;
  const mias = (e) => elegidas || (elegidas = new Set(guardado(e, "charlas", [])));
  function marcar(e, id) {
    const m = mias(e);
    if (m.has(id)) m.delete(id); else m.add(id);
    if (!m.size) soloMias = false;
    guardar(e, "charlas", [...m]);
    repintar();
  }

  const charlas = (d) => d.charlas || [];
  const dias = (d) => [...new Set(charlas(d).map((c) => c.dia))].filter(Boolean).sort();
  const salas = (d) => [...new Set(charlas(d).map((c) => c.sala))].filter(Boolean);
  /// El día que se muestra: el elegido o, sin elegir, hoy si es uno del congreso; si no, el que viene.
  const diaVisto = (e, d) => (verDia && dias(d).includes(verDia) ? verDia : dias(d).find((x) => x >= hoy(e)) || dias(d).slice(-1)[0] || "");

  // --- La hora: la del evento o la de quien mira ---------------------------------------------------
  const enSuHora = (ms) => new Intl.DateTimeFormat(idioma(), { hour: "2-digit", minute: "2-digit", hourCycle: "h23" }).format(new Date(ms));
  function otroHuso(e, d) {
    const c = charlas(d)[0];
    const ms = c && instante(c.dia, c.hora, e.huso);
    return !!ms && enSuHora(ms) !== c.hora;
  }
  const horaDe = (e, c, hora) => { const ms = miHora && instante(c.dia, hora, e.huso); return ms ? enSuHora(ms) : hora; };
  function horario(e, c) {
    if (c.estado === "pendiente" && c.atrasoMin >= 2) return [h("s", { "aria-label": llenar(t("Anunciada a las %1"), horaDe(e, c, c.hora)) }, horaDe(e, c, c.hora)),
      h("time", horaDe(e, c, c.horaEstimada))];
    return h("time", horaDe(e, c, c.hora));
  }

  // --- Arriba: qué hay ahora ---------------------------------------------------------------------------
  function enCurso(d) { const ids = d.actuales || (d.actual ? [d.actual] : []); return charlas(d).filter((c) => ids.includes(c.id)); }
  function tarjeta(titulo, c, pie) {
    return h("article.puesta", h("p.puesta-arriba", titulo), h("h2", vacia(c) ? limpio(c.titulo) : h("a", { href: "#charla-" + c.id }, limpio(c.titulo))),
      c.quien && h("p.puesta-quien", limpio(c.quien)), pie);
  }
  function ahora(e, d) {
    if (e.estado === "terminado") return null;
    const van = enCurso(d);
    const sigueEn = (sala) => charlas(d).find((c) => c.estado === "pendiente" && c.sala === sala && c.dia === hoy(e) && !vacia(c));
    if (van.length) return h("div.puestas", { "aria-live": "polite" }, van.map((c) => {
      const s = sigueEn(c.sala), preguntas = c.preguntasMs && BAEvento.ahora() >= c.preguntasMs;
      return tarjeta([h("span.estado.en_vivo", preguntas ? t("Ahora, preguntas") : t("Ahora")), c.sala && h("span", limpio(c.sala))], c,
        s && h("p.puesta-sigue", llenar(t("Sigue a las %1: %2"), horaDe(e, s, s.horaEstimada || s.hora), limpio(s.titulo))));
    }));
    const futuras = charlas(d).filter((c) => c.estado === "pendiente" && !vacia(c)).map((c) => [c.inicioMs || instante(c.dia, c.hora, e.huso), c]).filter(([ms]) => ms > BAEvento.ahora());
    if (!futuras.length) return null;
    const [ms, prox] = futuras[0];
    return h("div.puestas", tarjeta(h("span", prox.dia === hoy(e) ? t("Lo próximo") : t("Así empieza")), prox,
      h("p.puesta-sigue", ms - BAEvento.ahora() < 86400000 ? [t("Falta") + " ", reloj(ms, "0:00")] : mayuscula(dia(prox.dia)) + ", " + horaDe(e, prox, prox.hora))));
  }

  // --- El programa ----------------------------------------------------------------------------------------
  const opcion = (texto, puesta, hace, foco) => h("button.opcion", { type: "button", "aria-pressed": String(puesta), "data-foco": foco, al: { click: () => { hace(); repintar(); } } }, texto);
  function filtros(e, d) {
    if (!charlas(d).length) return null;
    const ds = dias(d), ss = salas(d), visto = diaVisto(e, d), n = mias(e).size;
    return [
      ds.length > 1 && h("div.filtro", { role: "group", "aria-label": t("Día") }, ds.map((x) => opcion(mayuscula(dia(x, true)), x === visto, () => { verDia = x; }, "dia-" + x))),
      (ss.length > 1 || n > 0) && h("div.filtro", { role: "group", "aria-label": t("Sala") },
        ss.length > 1 && [opcion(t("Todas las salas"), !verSala && !soloMias, () => { verSala = ""; soloMias = false; }, "sala-"),
          ss.map((x) => opcion(limpio(x), verSala === x && !soloMias, () => { verSala = x; soloMias = false; }, "sala-" + x))],
        n > 0 && opcion(llenar(t("Las que elegí (%1)"), n), soloMias, () => { soloMias = !soloMias; verSala = ""; }, "mias")),
      otroHuso(e, d) && h("p.husos", miHora ? t("Estás viendo los horarios de donde estás.") : llenar(t("Los horarios son de %1."), String(e.huso || "").split("/").pop().replace(/_/g, " ")), " ",
        h("button.enlace-boton", { type: "button", "data-foco": "huso", al: { click: () => { miHora = !miHora; repintar(); } } }, miHora ? t("Ver los del evento") : t("Ver en mi hora"))),
    ];
  }

  /// Dos elegidas a la misma hora en salas distintas: se avisa, para que decida antes.
  function seCruza(e, d, c) {
    if (!mias(e).has(c.id)) return null;
    const ini = (x) => x.inicioMs || instante(x.dia, x.hora, e.huso), fin = (x) => x.finMs || ini(x) + x.minutos * 60000;
    return charlas(d).find((x) => x.id !== c.id && mias(e).has(x.id) && x.estado !== "cancelada" && x.sala !== c.sala && ini(x) < fin(c) && ini(c) < fin(x)) || null;
  }

  function charla(e, d, c, enColumna) {
    const elegida = mias(e).has(c.id), cruza = seCruza(e, d, c);
    const doc = c.documento && (e.documentos || []).find((x) => x.id === c.documento);
    const estado = { actual: e.estado === "terminado" ? t("Ya pasó") : t("En vivo ahora"), hecho: c.video ? "" : t("Ya pasó"), cancelada: t("Cancelada") }[c.estado]
      || (c.atrasoMin >= 2 ? llenar(t("Se corrió %1 minutos"), c.atrasoMin) : "");
    if (vacia(c)) return h("li.pausa", { id: "charla-" + c.id }, h("div.hora", horario(e, c)), h("p", limpio(c.titulo), h("span", minutos(c.minutos))));
    return h("li.charla." + c.estado + (elegida ? ".elegida" : ""), { id: "charla-" + c.id },
      h("div.hora", horario(e, c), h("span", minutos(c.minutos + (c.sumadoMin || 0)))),
      h("div.que",
        estado && h("p.como" + (c.estado === "actual" && e.estado !== "terminado" ? ".estado.en_vivo" : ""), estado),
        h("h4", limpio(c.titulo)),
        c.quien && h("p.quien", h("b", limpio(c.quien)), c.cargo && h("span", limpio(c.cargo))),
        h("p.datos", [!enColumna && limpio(c.sala), c.distancia && t("A distancia"), c.idioma && limpio(c.idioma), c.preguntasMin ? llenar(t("%1 min de preguntas"), c.preguntasMin) : ""].filter(Boolean).join(", ")),
        c.resumen && h("p.resumen", limpio(c.resumen)),
        cruza && h("p.cruza", llenar(t("Se cruza con «%1»."), limpio(cruza.titulo))),
        h("div.hacer",
          c.video && h("a.boton", { href: c.video }, t("Ver el video")),
          doc && h("a.enlace-boton", { href: doc.pdf, target: "_blank" }, t("Bajar la presentación")),
          c.estado === "pendiente" && [
            h("button.boton.segundo", { type: "button", "aria-pressed": String(elegida), "data-foco": "elegir-" + c.id, al: { click: () => marcar(e, c.id) } }, elegida ? t("Elegida") : t("Me interesa")),
            alCalendario(e, { titulo: limpio(c.titulo), dia: c.dia, hora: c.hora, minutos: c.minutos, lugar: limpio(c.sala), detalle: [limpio(c.quien), e.nombre].filter(Boolean).join(". ") })])));
  }
  function programa(e, d) {
    const visto = diaVisto(e, d);
    const l = charlas(d).filter((c) => c.dia === visto && (!verSala || c.sala === verSala || !c.sala) && (!soloMias || mias(e).has(c.id)));
    if (!charlas(d).length) return null;
    if (!l.length) return h("p", soloMias ? t("Ese día no elegiste ninguna charla.") : t("Ese día no hay charlas en esa sala."));
    // Con varias salas a la vez, cada una es una columna: se ve qué se pierde quien elige otra.
    const columnas = !verSala && !soloMias ? salas(d).filter((s) => l.some((c) => c.sala === s)) : [];
    const lista = (cs, enColumna) => h("ol.charlas", cs.map((c) => charla(e, d, c, enColumna)));
    if (columnas.length < 2) return [h("h3", mayuscula(dia(visto))), lista(l)];
    const deTodas = l.filter((c) => !c.sala);
    return [h("h3", mayuscula(dia(visto))), deTodas.length ? lista(deTodas) : null,
      h("div.salas", columnas.map((s) => h("section.sala", { "aria-label": limpio(s) }, h("h3", limpio(s)), lista(l.filter((c) => c.sala === s), true))))];
  }

  // --- Después ------------------------------------------------------------------------------------------------
  function videos(e, d) {
    const l = charlas(d).filter((c) => c.video);
    if (!l.length) return ficha.anteriores(e);
    return h("ol.videos", l.map((c) => h("li", h("a", { href: c.video }, h("span.tapa", h("span", minutos(Math.max(1, c.terminoMs > c.empezoMs ? Math.round((c.terminoMs - c.empezoMs) / 60000) : c.minutos)))),
      h("b", limpio(c.titulo)), c.quien && h("span", limpio(c.quien))))));
  }

  // --- Los oradores: su ficha (la que se cargó o la que sale de la agenda) y sus charlas ------------------------
  function oradores(e, d) {
    const fichas = (e.info || {}).personas || [], l = [];
    const suma = (nombre, mas) => {
      let x = l.find((y) => y.nombre.toLocaleLowerCase() === nombre.toLocaleLowerCase());
      if (!x) l.push(x = { nombre, charlas: [] });
      for (const k in mas) if (mas[k] && !x[k]) x[k] = mas[k];
      return x;
    };
    for (const p of fichas) if (p.nombre) suma(limpio(p.nombre), { cargo: p.cargo, texto: p.texto, foto: p.foto });
    for (const c of charlas(d)) {
      if (vacia(c) || !c.quien || c.estado === "cancelada") continue;
      const quienes = limpio(c.quien).split(/\s*[,;]\s*/).filter(Boolean);
      for (const q of quienes) suma(q, quienes.length === 1 ? { cargo: limpio(c.cargo), foto: c.foto } : {}).charlas.push(c);
    }
    if (!l.length) return null;
    const iniciales = (n) => n.split(/\s+/).map((x) => x[0]).slice(0, 2).join("").toLocaleUpperCase();
    return h("ul.gente", l.map((p) => h("li",
      p.foto ? h("img", { src: "/evento/" + encodeURIComponent(p.foto), alt: "", loading: "lazy" }) : h("span.iniciales", { "aria-hidden": "true" }, iniciales(p.nombre)),
      h("div", h("h3", p.nombre), p.cargo && h("p.cargo", limpio(p.cargo)), p.texto && h("p", limpio(p.texto)),
        p.charlas.map((c) => h("a.enlace-boton", { href: "#charla-" + c.id, al: { click: () => { verDia = c.dia; verSala = ""; soloMias = false; repintar(); } } }, limpio(c.titulo)))))));
  }

  function auspiciantes(e, d) {
    const l = d.auspiciantes || [];
    if (!l.length) return ficha.auspiciantes(e);
    return h("ul.auspiciantes", l.map((x) => h("li", h(x.enlace ? "a" : "span", { href: x.enlace },
      x.logo ? h("img", { src: "/evento/" + encodeURIComponent(x.logo), alt: x.nombre, loading: "lazy" }) : x.nombre))));
  }

  Oficio.pagina({
    bajada: (e) => (e.bajada ? h("span", limpio(e.bajada)) : null),
    cuando: (e, d) => {
      const ds = dias(d), i = e.info || {};
      const dia1 = ds[0] || e.fecha, dia2 = ds.length > 1 ? ds[ds.length - 1] : "";
      const x = [dia1 && mayuscula(dia2 ? llenar(t("%1 al %2"), dia(dia1), dia(dia2)) : dia(dia1)), limpio(i.lugar)].filter(Boolean).join(", ");
      return x ? h("span", x) : null;
    },
    ahora, filtros, programa, videos, oradores, auspiciantes,
    inscripcion: ficha.inscripcion, avisos: ficha.avisos, enlaces: ficha.enlaces, sede: ficha.lugar,
  });
})();
