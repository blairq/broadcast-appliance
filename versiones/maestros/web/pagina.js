// La página de OurClass: los documentos de la clase, la consigna con su tiempo y las tareas.
// Los datos son los de la clase del programa (e.oficio, tipo «clase»). De los alumnos no sale nada:
// ni quién habla, ni quién pregunta, ni quién vino (reglas.json).
"use strict";
(function () {
  const { h, t, llenar, dia, hoy, mayuscula, guardado, guardar, repintar, reloj, documento, alCalendario, ficha, enElMinuto } = Oficio;
  const enClase = (e) => e.estado === "en_vivo" || e.estado === "pausa";

  function tema(e, d) { return h("span", d.tema || e.nombre); }

  function datos(e, d) {
    const cuando = e.inicioMs ? new Intl.DateTimeFormat(Oficio.idioma(), { weekday: "long", day: "numeric", month: "long", hour: "numeric", minute: "2-digit",
      hour12: Oficio.idioma().startsWith("en"), timeZone: e.huso || undefined }).format(new Date(e.inicioMs)) : e.fecha ? dia(e.fecha) : "";
    const falta = e.estado === "proximo" && e.inicioMs > BAEvento.ahora() && e.inicioMs - BAEvento.ahora() < 86400000;
    return [
      d.tema && e.nombre && d.tema !== e.nombre && h("p.materia", e.nombre),
      d.objetivo && h("p.objetivo", d.objetivo),
      e.estado === "terminado" ? h("p.cuando", t("La clase terminó. Acá quedan los documentos y las tareas."))
        : enClase(e) ? h("p.cuando", h("span.estado.en_vivo", e.estado === "pausa" ? t("En pausa") : t("En clase")))
          : cuando && h("p.cuando", mayuscula(cuando), falta && [h("br"), t("Falta") + " ", reloj(e.inicioMs, "0:00")]),
    ];
  }

  // --- Lo que hay que hacer en este momento -------------------------------------------------------
  function ahora(e, d) {
    // Entrar sirve desde antes de empezar; contestar, solo con la pregunta abierta.
    const contestar = !!e.votacionAbierta && !!e.publicoUrl, entrar = e.estado !== "terminado" && !!d.entrada;
    const botones = (contestar || entrar) && h("div.entradas",
      contestar && h("a.boton.contestar", { href: e.publicoUrl }, t("Contestar la pregunta")),
      entrar && h("a.boton", { href: d.entrada }, t("Entrar a la clase")),
      entrar && h("p.nota", t("Entrás desde el navegador, con cámara y micrófono si querés. Escribí tu nombre y apellido: así quedás presente.")));
    if (!enClase(e)) return botones || null;
    const c = d.consigna, m = (d.momentos || []).find((x) => x.estado === "actual");
    if (c && c.titulo) {
      const corre = c.hastaMs > 0;
      return [h("div.consigna" + (corre ? ".con-tiempo" : ""),
        h("div", h("h2", c.titulo), c.detalle && h("p", c.detalle)),
        corre && h("p.cuenta", reloj(c.hastaMs, t("¡Tiempo!")))), botones];
    }
    return [m && h("p.momento-actual", t("Ahora:") + " ", h("b", m.titulo)), botones];
  }

  // --- Los documentos, por momento de la clase ----------------------------------------------------
  function documentos(e, d) {
    const docs = e.documentos || [], mats = d.materiales || [];
    const usados = new Set();
    const uno = (m) => {
      const doc = m.documento && docs.find((x) => x.id === m.documento);
      if (doc) { usados.add(doc.id); return documento(Object.assign({}, doc, { titulo: m.titulo || doc.titulo })); }
      return m.enlace ? h("a.papel.por-enlace", { href: m.enlace }, h("span.papel-tapa", h("span", sitio(m.enlace))), h("span.papel-texto", h("b", m.titulo || sitio(m.enlace)), h("small", t("Se abre en otro sitio")))) : null;
    };
    const grupos = (d.momentos || []).map((x) => [x.titulo, x.estado === "actual", mats.filter((m) => m.momento === x.id).map(uno).filter(Boolean)]);
    const conocidos = new Set((d.momentos || []).map((x) => x.id));
    const sueltos = mats.filter((m) => !conocidos.has(m.momento)).map(uno).filter(Boolean);
    for (const x of docs) if (!usados.has(x.id)) sueltos.push(documento(x));
    const conAlgo = grupos.filter((g) => g[2].length);
    if (!conAlgo.length) return sueltos.length ? h("div.papeles", sueltos) : null;
    if (sueltos.length) conAlgo.push([t("Para toda la clase"), false, sueltos]);
    return h("div.carpetas", conAlgo.map(([titulo, actual, l]) => h("div.carpeta" + (actual && enClase(e) ? ".actual" : ""),
      h("h3", titulo, actual && enClase(e) && h("small", t("ahora"))), h("div.papeles", l))));
  }
  function sitio(u) { try { return new URL(u).hostname.replace(/^www\./, ""); } catch (err) { return ""; } }

  // --- Las tareas: lo que cada alumno tilda queda en su celular -------------------------------------
  function tareas(e, d) {
    const l = d.tareas || [];
    if (!l.length) return null;
    const hechas = new Set(guardado(e, "tareas", []));
    const tildar = (id, si) => { if (si) hechas.add(id); else hechas.delete(id); guardar(e, "tareas", [...hechas]); repintar(); };
    const hay = l.filter((x) => hechas.has(x.id)).length;
    return [
      h("ul.lista-tareas", l.map((x) => {
        const id = "tarea-" + x.id, lista = hechas.has(x.id);
        const vencida = /^\d{4}-/.test(x.entrega || "") && x.entrega < hoy(e) && !lista;
        return h("li" + (lista ? ".hecha" : ""),
          h("label", { for: id }, h("input", { type: "checkbox", id, checked: lista, "data-foco": id, al: { change: (ev) => tildar(x.id, ev.target.checked) } }),
            h("span", h("b", x.titulo), x.detalle && h("span.detalle", x.detalle),
              x.entrega && h("span.entrega", llenar(vencida ? t("Se entregaba el %1") : t("Se entrega el %1"), dia(x.entrega))))),
          !lista && !vencida && /^\d{4}-/.test(x.entrega || "") && alCalendario(e, { titulo: x.titulo, dia: x.entrega, detalle: x.detalle }));
      })),
      h("p.nota", hay === l.length ? t("Terminaste todas las tareas.") : llenar(t("Hiciste %1 de %2. Lo que tildás queda solo en este aparato."), hay, l.length)),
    ];
  }

  function plan(e, d) {
    const l = d.momentos || [];
    if (!l.length) return null;
    const videos = l.map((x) => (x.estado === "pendiente" ? null : enElMinuto(e, x)));
    return [
      videos.some(Boolean) && h("p.nota", t("¿Te perdiste algo? Tocá un tema para ver el video desde ahí.")),
      h("ol.plan", l.map((x, i) => {
        const v = videos[i];
        return h("li" + (enClase(e) || e.estado === "terminado" ? "." + x.estado : "") + (v ? ".con-video" : ""), { "aria-current": x.estado === "actual" && enClase(e) ? "step" : null },
          v ? h("a", { href: v.url, "aria-label": llenar(t("Ver el video desde «%1»"), x.titulo) }, h("span", x.titulo), h("b", BAEvento.duracion(v.seg))) : h("span", x.titulo),
          !v && x.minutos > 0 && h("small", llenar(t("%1 min"), x.minutos)));
      })),
    ];
  }

  Oficio.pagina({ tema, datos, ahora, documentos, tareas, plan, avisos: ficha.avisos, anteriores: ficha.anteriores, proximas: ficha.proximos, enlaces: ficha.enlaces });
})();
