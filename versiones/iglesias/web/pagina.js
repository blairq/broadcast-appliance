// La página de OurWorship: el video, lo que se canta o se lee ahora y el orden de la celebración.
// Los datos son los del cancionero del programa (e.oficio, tipo «cancionero»): el programa manda las
// letras y las lecturas solo si se marcó que se pueden publicar; de lo demás llega el título.
"use strict";
(function () {
  const { h, t, llenar, dia, mayuscula, hoy, guardado, guardar, ficha, repintar, reloj, idioma } = Oficio;

  // --- El tamaño de la letra: lo elige cada persona y queda en su celular ----------------------
  const TAMANOS = [1, 1.25, 1.5, 1.8];
  let tamano = null;
  function letra(e, d) {
    if (tamano === null) tamano = Math.min(TAMANOS.length - 1, Math.max(0, +guardado(e, "letra", 0) || 0));
    document.documentElement.style.setProperty("--cuerpo", TAMANOS[tamano]);
    if (!(d.orden || []).length) return null;
    const boton = (paso, texto, nombre) => h("button.boton.segundo", { type: "button", "aria-label": nombre, "data-foco": "letra" + paso,
      disabled: tamano + paso < 0 || tamano + paso >= TAMANOS.length, al: { click: () => { tamano += paso; guardar(e, "letra", tamano); repintar(); } } }, texto);
    return [h("div.tamano", { role: "group", "aria-label": t("Tamaño de la letra") }, boton(-1, "A−", t("Letra más chica")), boton(1, "A+", t("Letra más grande"))),
      conVideo(e) && h("div.atraso", { role: "group", "aria-label": t("Que la letra vaya con el video") },
        h("span", llenar(t("La letra espera %1 s al video"), String(espera(e)))), esperar(e, -5, "−5 s"), esperar(e, 5, "+5 s"))];
  }

  // --- La letra espera al video -------------------------------------------------------------------
  // El orden llega al instante y el video, unos segundos después: sin esperar, la hoja se adelanta. Cuánto
  // depende de cada conexión, así que se corrige en cada celular.
  const ESPERA = 10;
  const conVideo = (e) => enVivo(e) && (e.vivos || []).length > 0;
  const espera = (e) => Math.min(60, Math.max(0, +guardado(e, "espera", ESPERA) || 0));
  const esperar = (e, seg, texto) => h("button.boton.segundo", { type: "button", "data-foco": "espera" + seg, disabled: espera(e) + seg < 0 || espera(e) + seg > 60,
    al: { click: () => { guardar(e, "espera", espera(e) + seg); repintar(); } } }, texto);
  let cola = [], despierta = 0;
  function actualDe(e, d) {
    if (!conVideo(e)) { cola = []; return d.actual; }
    const ya = Date.now(), firma = JSON.stringify(d.actual || null);
    // Lo que estaba al abrir la página se muestra sin esperar.
    if (!cola.length || cola[cola.length - 1].firma !== firma) cola.push({ firma, actual: d.actual, desde: cola.length ? ya : 0 });
    const lista = (x) => x.desde + espera(e) * 1000 <= ya;
    while (cola.length > 1 && lista(cola[1])) cola.shift();
    clearTimeout(despierta);
    if (cola.length > 1) despierta = setTimeout(repintar, Math.max(50, cola[1].desde + espera(e) * 1000 - ya));
    return cola[0].actual;
  }

  // --- Lo que pasa ahora ------------------------------------------------------------------------
  const enVivo = (e) => e.estado === "en_vivo" || e.estado === "pausa";
  const lugarDe = (e, d, actual) => (enVivo(e) && actual ? (d.orden || []).findIndex((x) => x.id === actual.item) : -1);
  const clase = (x) => (x.tipo === "canto" ? t("Canto") : x.tipo === "lectura" ? t("Lectura") : "");

  function cabeza(e) {
    const falta = e.estado === "proximo" && e.inicioMs > BAEvento.ahora();
    const hora = falta ? new Intl.DateTimeFormat(idioma(), { hour: "numeric", minute: "2-digit", hour12: idioma().startsWith("en"), timeZone: e.huso || undefined }).format(new Date(e.inicioMs)) : "";
    const cuando = [e.fecha ? mayuscula(dia(e.fecha)) : "", hora].filter(Boolean).join(", ");
    const donde = [e.info && e.info.presenta, e.info && e.info.lugar].filter(Boolean).join(", ");
    const dias = Math.floor((e.inicioMs - BAEvento.ahora()) / 86400000);
    return [
      (cuando || donde) && h("p.datos", [cuando, donde].filter(Boolean).join(" · ")),
      enVivo(e) ? h("p.estado.en_vivo", t("En vivo ahora"))
        : falta ? h("p.falta", dias > 1 ? llenar(t("Faltan %1 días"), String(dias)) : [t("Falta") + " ", reloj(e.inicioMs, "0:00")])
          : e.estado === "terminado" ? h("p.estado", t("La celebración terminó. El video queda acá.")) : null,
    ];
  }
  /// Sin video ni orden cargado, que se entienda que el enlace es el correcto.
  const todavia = (e, d) => ((e.vivos || []).length || (d.orden || []).length ? null
    : h("p.todavia", t("Estás en el lugar correcto. El video y el orden van a aparecer acá.")));
  function ahora(e, d) {
    const actual = actualDe(e, d), i = lugarDe(e, d, actual);
    if (i < 0) return null;
    const x = d.orden[i], parte = actual.parte;
    const texto = typeof parte === "number" ? (x.partes || [])[parte] : "";
    return [h("p.ceja", [t("Ahora"), clase(x)].filter(Boolean).join(" · ")), h("h3", x.titulo), (x.cita || x.autor) && h("p.cita", x.cita || x.autor),
      texto && h("p.letra", texto)];
  }

  // --- La hoja: todo el orden, con cada letra para abrir ------------------------------------------
  function orden(e, d) {
    const l = d.orden || [];
    if (!l.length) return null;
    const actual = actualDe(e, d), i = lugarDe(e, d, actual);
    return h("ol.orden", l.map((x, k) => {
      const titulo = [h("span.titulo", x.titulo), (x.cita || x.autor) && h("span.cita", x.cita || x.autor), k === i && h("span.va", t("Ahora"))];
      const partes = x.partes || [];
      return h("li" + (k === i ? ".actual" : k < i ? ".paso" : ""), { "aria-current": k === i ? "step" : null },
        partes.length ? h("details", { open: abiertos.has(x.id), al: { toggle: (ev) => { if (ev.target.open) abiertos.add(x.id); else abiertos.delete(x.id); } } },
          h("summary", { "data-foco": "o" + x.id }, titulo),
          h("div.letra", partes.map((p, n) => h("p" + (k === i && actual.parte === n ? ".va-aca" : ""), p)))) : h("div.renglon", titulo));
    }));
  }
  const abiertos = new Set();

  function lugar(e) {
    const base = ficha.lugar(e), contacto = (e.info || {}).contacto;
    return base || contacto ? [base, contacto && h("p.contacto", llenar(t("Para comunicarte: %1"), contacto))] : null;
  }
  Oficio.pagina({
    cabeza, letra, todavia, ahora, orden, lugar,
    avisos: ficha.avisos, proximas: ficha.proximos, colaborar: ficha.colaborar, anteriores: ficha.anteriores,
  });
})();
