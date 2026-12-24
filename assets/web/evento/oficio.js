// oficio.js — las piezas de la página propia de cada versión (versiones/<id>/web/).
//
// Se carga después de vivo.js. La página trae en el HTML sus secciones con una caja adentro:
//
//   <section id="llave" hidden><h2 data-i18n="Llave">Llave</h2><div data-caja="llave"></div></section>
//
// y su pagina.js dice con qué se llena cada una:
//
//   Oficio.pagina({
//     llave: (e, d) => d.rondas.length ? [ …nodos… ] : null,   // null o []: la sección no se ve
//   });
//
// `e` es el estado del evento (/api/v1/evento) y `d` lo propio del oficio (e.oficio.datos, {} si
// no hay nada cargado). Una caja se rehace solo si cambió lo que muestra, así no se pierde dónde
// iba leyendo la persona ni parpadea cada dos segundos. Un enlace del menú a una sección que no
// se ve se esconde con ella.
//
// Los nodos se arman con h(): el texto va siempre como texto (nunca como HTML) y un enlace solo
// puede ser http(s) o de este sitio, porque lo que se muestra lo escribió una persona.
"use strict";
(function () {
  const t = (s, op) => (window.BAi18n ? window.BAi18n.t(s, op) : op && typeof op.n === "number" ? s.replace(/%L?n/g, String(op.n)) : s);
  const llenar = (s, ...v) => s.replace(/%([1-9])/g, (m, k) => (k - 1 < v.length ? String(v[k - 1]) : m));
  const SVG = "http://www.w3.org/2000/svg";

  function enlaceSeguro(u) {
    u = String(u || "");
    return /^(https?:\/\/|\/(?!\/)|#|blob:|[\w-]+\.html)/.test(u) ? u : "";
  }

  /// h("a.boton", { href }, "texto", otroNodo, [más nodos], null) → el elemento.
  function h(que, at, ...hijos) {
    if (at instanceof Node || typeof at !== "object" || at === null || Array.isArray(at)) { hijos.unshift(at); at = {}; }
    const [etiqueta, ...clases] = que.split(".");
    const svg = /^(svg|path|circle|g|line|text|rect)$/.test(etiqueta);
    const el = svg ? document.createElementNS(SVG, etiqueta) : document.createElement(etiqueta || "div");
    if (clases.length) el.setAttribute("class", clases.join(" "));
    for (const k in at) {
      const v = at[k];
      if (v === null || v === undefined || v === false) continue;
      if (k === "al") for (const ev in v) el.addEventListener(ev, v[ev]);
      else if (k === "href" || k === "src") {
        const u = enlaceSeguro(v);
        if (!u) continue;
        el.setAttribute(k, u);
        if (k === "href" && /^https?:/.test(u)) { el.target = "_blank"; el.rel = "noopener"; }
      } else if (k === "estilo") for (const p in v) el.style.setProperty(p, v[p]);
      else el.setAttribute(k, v === true ? "" : String(v));
    }
    for (const x of hijos.flat(Infinity)) if (x !== null && x !== undefined && x !== false && x !== "") el.append(x);
    return el;
  }

  // --- Días y horas ------------------------------------------------------------------------
  const idioma = () => (window.BAi18n && window.BAi18n.idioma && !(window.BAi18n.perfil && window.BAi18n.perfil.fuente) ? window.BAi18n.idioma : "es-AR");
  function diaDe(s) {
    const m = /^(\d{4})-(\d{2})-(\d{2})$/.exec(s || "");
    return m ? new Date(Date.UTC(+m[1], +m[2] - 1, +m[3])) : null;
  }
  /// «sábado 14 de marzo»; con `corta`, «sáb 14 mar».
  function dia(s, corta) {
    const d = diaDe(s);
    if (!d) return s || "";
    const f = corta ? { weekday: "short", day: "numeric", month: "short" } : { weekday: "long", day: "numeric", month: "long" };
    return new Intl.DateTimeFormat(idioma(), Object.assign({ timeZone: "UTC" }, f)).format(d);
  }
  const cuando = (x, corta) => [dia(x.dia, corta), x.hora].filter(Boolean).join(", ");
  /// Hoy en el huso del evento, «AAAA-MM-DD».
  function hoy(e) {
    try { return new Intl.DateTimeFormat("en-CA", { timeZone: (e && e.huso) || undefined }).format(new Date(BAEvento.ahora())); }
    catch (err) { return new Date(BAEvento.ahora()).toISOString().slice(0, 10); }
  }
  const mayuscula = (s) => (s ? s[0].toLocaleUpperCase() + s.slice(1) : s);

  /// El instante de «AAAA-MM-DD» y «HH:MM» en un huso (ms). El desfasaje se busca para ESE día.
  function instante(d, hora, huso) {
    const f = diaDe(d), m = /^(\d{1,2}):(\d{2})$/.exec(hora || "");
    if (!f || !m) return 0;
    const como = f.getTime() + (+m[1] * 60 + +m[2]) * 60000;
    if (!huso) return new Date(f.getUTCFullYear(), f.getUTCMonth(), f.getUTCDate(), +m[1], +m[2]).getTime();
    const enHuso = (ms) => {
      const p = {};
      for (const x of new Intl.DateTimeFormat("en-US", { timeZone: huso, hourCycle: "h23", year: "numeric", month: "2-digit", day: "2-digit",
        hour: "2-digit", minute: "2-digit" }).formatToParts(new Date(ms))) p[x.type] = +x.value;
      return Date.UTC(p.year, p.month - 1, p.day, p.hour, p.minute);
    };
    try {
      const uno = como - (enHuso(como) - como);
      return uno - (enHuso(uno) - como);
    } catch (err) { return 0; }
  }
  /// El botón que baja una cita para el calendario del celular. `c`: {titulo, dia, hora, minutos, lugar, detalle,
  /// enlace (http o https: se toca desde la cita), huso (el de esa hora, si no es el del evento)}.
  function alCalendario(e, c, texto) {
    const ini = instante(c.dia, c.hora, c.huso || e.huso);
    const enlace = /^https?:\/\/\S+$/i.test(c.enlace || "") ? c.enlace : "";
    // Muchos calendarios no muestran URL: el enlace va también en el detalle.
    const detalle = [c.detalle, enlace].filter(Boolean).join("\n");
    if (!ini && !diaDe(c.dia)) return null;
    const z = (ms) => new Date(ms).toISOString().replace(/[-:]|\.\d{3}/g, "");
    const esc = (s) => String(s || "").replace(/[\\;,]/g, "\\$&").replace(/\r?\n/g, "\\n");
    const solo = String(c.dia || "").replace(/-/g, "");
    const siguiente = diaDe(c.dia) ? new Date(diaDe(c.dia).getTime() + 86400000).toISOString().slice(0, 10).replace(/-/g, "") : "";
    const lineas = ["BEGIN:VCALENDAR", "VERSION:2.0", "PRODID:-//Broadcast Appliance//evento//ES", "BEGIN:VEVENT",
      "UID:" + solo + "-" + Array.from(c.titulo || "").reduce((a, x) => (a * 31 + x.codePointAt(0)) >>> 0, 7).toString(36) + "@evento",
      "DTSTAMP:" + z(Date.now()),
      ini ? "DTSTART:" + z(ini) : "DTSTART;VALUE=DATE:" + solo,
      ini ? "DTEND:" + z(ini + (c.minutos || 60) * 60000) : "DTEND;VALUE=DATE:" + siguiente,
      "SUMMARY:" + esc(c.titulo), c.lugar ? "LOCATION:" + esc(c.lugar) : "", detalle ? "DESCRIPTION:" + esc(detalle) : "", enlace ? "URL:" + enlace : "",
      "END:VEVENT", "END:VCALENDAR"].filter(Boolean);
    return h("button.enlace-boton", { type: "button", "aria-label": llenar(t("Agendar %1"), c.titulo || ""), al: { click: () => {
      const u = URL.createObjectURL(new Blob([lineas.join("\r\n") + "\r\n"], { type: "text/calendar" }));
      const a = document.createElement("a");
      a.href = u; a.download = (c.titulo || "evento").replace(/[^\p{L}\p{N} -]/gu, "").trim().slice(0, 60) + ".ics";
      a.click();
      setTimeout(() => URL.revokeObjectURL(u), 10000);
    } } }, texto || t("Agendar"));
  }

  // --- Lo que cada persona guarda en su celular ----------------------------------------------
  // Queda en ese navegador: a la sala no va nada.
  const llave = (e, que) => "ba-oficio-" + que + "-" + (e.nombre || "") + "-" + (e.fecha || "");
  function guardado(e, que, def) {
    try { const v = JSON.parse(localStorage.getItem(llave(e, que))); return v === null ? def : v; } catch (err) { return def; }
  }
  function guardar(e, que, v) { try { localStorage.setItem(llave(e, que), JSON.stringify(v)); } catch (err) { /* sin guardar */ } }

  // --- Piezas que usan varias páginas ----------------------------------------------------------
  const peso = (b) => (b > 1e6 ? (b / 1e6).toLocaleString(idioma(), { maximumFractionDigits: 1 }) + " MB" : Math.max(1, Math.round((b || 0) / 1e3)) + " kB");
  function documento(d) {
    return h("a.papel", { href: d.pdf, target: "_blank" },
      h("span.papel-tapa", d.miniatura ? h("img", { src: d.miniatura, alt: "", loading: "lazy" }) : h("span", "PDF")),
      h("span.papel-texto", h("b", d.titulo), d.descripcion && h("span", d.descripcion),
        h("small", [d.paginas ? t("%n página", { n: d.paginas }) : "", peso(d.bytes)].filter(Boolean).join(", "))));
  }
  const documentos = (lista) => (lista.length ? h("div.papeles", lista.map(documento)) : null);

  /// Lo fijo de la página (e.info): las mismas listas en las diez, cada una con su nombre.
  const ficha = {
    avisos: (e) => { const l = (e.info || {}).avisos || []; return l.length ? h("ul.avisos", l.map((a) => h("li", h("b", a.titulo), a.texto && h("p", a.texto)))) : null; },
    proximos: (e) => {
      const l = ((e.info || {}).proximos || []).filter((x) => !x.dia || x.dia >= hoy(e));
      return l.length ? h("ul.fechas", l.map((x) => h("li",
        h("time", { datetime: x.dia }, mayuscula(cuando(x, true))), h("div", h("b", x.titulo), x.detalle && h("span", x.detalle)),
        alCalendario(e, x)))) : null;
    },
    anteriores: (e) => {
      const l = (e.info || {}).anteriores || [];
      return l.length ? h("ul.fechas", l.map((x) => h("li",
        h("time", { datetime: x.dia }, mayuscula(dia(x.dia, true))), h("div", h("b", x.titulo), x.detalle && h("span", x.detalle)),
        x.enlace && h("a.enlace-boton", { href: x.enlace, "aria-label": llenar(t("Ver el video de %1"), x.titulo || "") }, t("Ver el video"))))) : null;
    },
    enlaces: (e) => { const l = (e.info || {}).enlaces || []; return l.length ? h("ul.enlaces", l.map((x) => h("li", h("a", { href: x.enlace }, h("b", x.titulo), x.detalle && h("span", x.detalle))))) : null; },
    lugar: (e) => {
      const i = e.info || {};
      return i.lugar || i.direccion ? [h("p.lugar", i.lugar && h("b", i.lugar), i.direccion && h("span", i.direccion)),
        i.mapa && h("a.boton.segundo", { href: i.mapa }, t("Cómo llegar"))] : null;
    },
    auspiciantes: (e) => {
      const l = (e.info || {}).auspiciantes || [];
      return l.length ? h("ul.auspiciantes", l.map((x) => h("li", h(x.enlace ? "a" : "span", { href: x.enlace },
        x.foto ? h("img", { src: "/evento/" + encodeURIComponent(x.foto), alt: x.nombre || "", loading: "lazy" }) : x.nombre)))) : null;
    },
    fotos: (e) => {
      const l = (e.info || {}).fotos || [];
      return l.length ? h("div.fotos", l.map((x) => h("figure", h("img", { src: "/evento/" + encodeURIComponent(x.foto), alt: x.texto || "", loading: "lazy" }),
        x.texto && h("figcaption", x.texto)))) : null;
    },
    colaborar: (e) => {
      const i = e.info || {};
      if (!i.colaborarTexto && !i.colaborarDato && !i.colaborarEnlace) return null;
      return [i.colaborarTexto && h("p", i.colaborarTexto), i.colaborarDato && copiable(i.colaborarDato),
        i.colaborarEnlace && h("a.boton", { href: i.colaborarEnlace }, t("Colaborar"))];
    },
  };
  /// Inscribirse con nombre y correo (e.inscripcion). Los datos van al padrón de quien organiza y no
  /// vuelven a salir; en este navegador queda solo que ya se anotó.
  ficha.inscripcion = (e) => {
    if (!e.inscripcion) return null;
    if (guardado(e, "inscripto", false)) return h("p.inscripto", { role: "status" }, t("Ya estás en la lista. Te esperamos."));
    if (!e.inscripcion.abierta) return h("p", t("Se completó el cupo."));
    const errores = { nombre: t("Escribí tu nombre."), correo: t("Revisá el correo: falta algo."), cerrada: t("La inscripción se cerró."),
      despues: t("Hay muchas inscripciones juntas. Probá de nuevo en unos minutos."), clave: t("Abrí el enlace completo de la invitación.") };
    const mal = h("p.inscripcion-mal", { role: "alert", id: "inscripcion-mal" });
    const boton = h("button.boton", { type: "submit" }, t("Inscribirme"));
    return h("form.inscripcion", { novalidate: true, al: { submit: async (ev) => {
      ev.preventDefault();
      const f = new FormData(ev.target);
      boton.disabled = true;
      const cual = await BAEvento.inscribir({ nombre: f.get("nombre"), correo: f.get("correo") });
      boton.disabled = false;
      mal.textContent = cual ? errores[cual] || t("No se pudo enviar. Probá de nuevo.") : "";
      if (cual) { const c = ev.target.elements[cual]; if (c) c.focus(); return; }
      guardar(e, "inscripto", true);
      repintar();
    } } },
    h("label", h("span", t("Nombre y apellido")), h("input", { name: "nombre", autocomplete: "name", maxlength: 80, required: true, "aria-describedby": "inscripcion-mal" })),
    h("label", h("span", t("Correo")), h("input", { name: "correo", type: "email", autocomplete: "email", maxlength: 120, required: true, "aria-describedby": "inscripcion-mal" })),
    boton, mal, h("p.nota-inscripcion", { "data-quedan": "" }), h("p.nota-inscripcion", t("Tus datos los ve solo quien organiza.")));
  };
  // Lo que queda del cupo cambia mientras alguien escribe: va aparte, así el formulario no se rehace.
  function quedan(e) {
    const n = e.inscripcion ? e.inscripcion.quedan : null;
    for (const el of document.querySelectorAll("[data-quedan]")) el.textContent = typeof n === "number" ? llenar(t("Lugares que quedan: %1"), n) : "";
  }
  /// Un dato para copiar con un toque (un alias, una dirección).
  function copiable(texto) {
    const b = h("button.boton.segundo", { type: "button", al: { click: async () => {
      try { await navigator.clipboard.writeText(texto); b.textContent = t("Copiado"); setTimeout(() => { b.textContent = t("Copiar"); }, 2000); } catch (err) { /* se copia a mano */ }
    } } }, t("Copiar"));
    return h("p.copiable", h("code", texto), b);
  }

  /// Una cuenta regresiva («12:05», «2 días 3 h»). El texto lo pone el reloj de abajo, así la
  /// caja no se rehace cada segundo.
  const reloj = (ms, alFin) => h("span.num", { "data-hasta": ms, "data-fin": alFin || "" });
  function relojes() {
    for (const el of document.querySelectorAll("[data-hasta]")) {
      const falta = (+el.dataset.hasta - BAEvento.ahora()) / 1000;
      const x = falta > 0 ? BAEvento.duracion(falta) : el.dataset.fin;
      if (el.textContent !== x) el.textContent = x;
    }
  }

  // --- La página ----------------------------------------------------------------------------
  let cajas = null, al = null, ultimo = null;
  const firmas = {};
  function pintar(e) {
    ultimo = e;
    const raiz = document.documentElement;
    if (e.tema) raiz.dataset.tema = e.tema; else delete raiz.dataset.tema;
    raiz.dataset.estado = e.estado || "";
    raiz.lang = idioma().split("-")[0];
    // Una página con clave, abierta sin ella: solo lo que explica cómo entrar.
    const cerrada = !!e.conClave && !e.abierta;
    raiz.classList.toggle("cerrada", cerrada && raiz.hasAttribute("data-todo-con-clave") || cerrada && !!e.privada);
    avisoPrivada(cerrada && e.privada);
    for (const x of document.querySelectorAll("[data-sin-clave]")) x.hidden = !cerrada;
    for (const x of document.querySelectorAll("[data-clave-mal]")) x.hidden = !(cerrada && e.claveMal);
    const d = (e.oficio && e.oficio.datos) || {};
    for (const nombre in cajas) {
      const caja = document.querySelector('[data-caja="' + nombre + '"]');
      if (!caja) continue;
      let nodos = null;
      try { nodos = cajas[nombre](e, d); } catch (err) { console.error(nombre, err); }
      nodos = [nodos].flat(Infinity).filter(Boolean);
      const seccion = caja.closest("section, [data-parte]");
      if (seccion) seccion.hidden = !nodos.length;
      const molde = document.createElement("div");
      molde.append(...nodos);
      if (firmas[nombre] === molde.innerHTML) continue;
      firmas[nombre] = molde.innerHTML;
      // El foco no se pierde si la caja se rehace mientras alguien la usa con el teclado.
      const foco = caja.contains(document.activeElement) ? document.activeElement.dataset.foco : "";
      caja.replaceChildren(...molde.childNodes);
      if (foco) { const x = caja.querySelector('[data-foco="' + CSS.escape(foco) + '"]'); if (x) x.focus({ preventScroll: true }); }
    }
    for (const a of document.querySelectorAll('.indice a[href^="#"]')) {
      const s = document.getElementById(a.getAttribute("href").slice(1));
      a.hidden = !s || s.hidden || !!s.closest("[hidden]");
    }
    // Un menú con un solo enlace no lleva a ningún lado que no se vea ya.
    for (const m of document.querySelectorAll(".indice")) m.hidden = m.querySelectorAll("a:not([hidden])").length < 2;
    if (al) al(e, d);
    quedan(e);
    relojes();
  }
  /// Un evento privado (sitio.json → privada) en una página que no trae su propio cartel.
  function avisoPrivada(si) {
    let x = document.getElementById("pagina-privada");
    if (si && !x && !document.querySelector("[data-sin-clave]")) {
      x = h("section.sin-clave", { id: "pagina-privada", "data-sin-clave": "" }, h("h2", t("Esta página es privada")),
        h("p", t("Para verla, abrila con el enlace completo que te mandaron.")));
      (document.querySelector("main") || document.body).prepend(x);
    }
    if (x) x.hidden = !si;
  }
  const repintar = () => { if (ultimo) pintar(ultimo); };

  // Sin noticias de la sala (se cortó internet, acá o allá): se dice, y de qué hora es lo que se ve.
  // Se consulta cada 3 s; se espera bastante más para no avisar por un pedido lento.
  // Se le pregunta a vivo.js y no al aviso de cambios, que en una página quieta no llega nunca.
  let desde = 0; // no antes de esto: la página recién abierta o recién desbloqueada
  const kSinNoticiasMs = 25000;
  function conexion() {
    const llego = BAEvento.llego();
    const mal = llego > 0 && Date.now() > desde && Date.now() - llego > kSinNoticiasMs && !document.hidden;
    let x = document.getElementById("sin-conexion");
    if (mal && !x) {
      const hora = new Intl.DateTimeFormat(idioma(), { hour: "2-digit", minute: "2-digit", hour12: idioma().startsWith("en") }).format(new Date(llego));
      x = h("p.sin-conexion", { id: "sin-conexion", role: "status" }, llenar(t("Sin conexión. Lo que ves es de las %1."), hora));
      document.body.append(x);
    } else if (!mal && x) x.remove();
  }

  /// El botón que abre WhatsApp con `texto` y la dirección de la página. En una página con clave no
  /// sale: compartirla sería repartir la clave, y sin ella el enlace no sirve. Guardada en una carpeta
  /// (estatico.js), la dirección es la de esa carpeta; abierta con doble clic no tiene.
  function compartir(e, texto) {
    if (e.conClave || !/^http/.test(location.protocol)) return null;
    const pagina = window.BAEstatico ? location.href.split(/[?#]/)[0].replace(/index\.html$/, "") : location.origin + "/";
    const limpio = String(texto || e.nombre || "").trim();
    return h("a.boton.segundo.compartir", { href: "https://wa.me/?text=" + encodeURIComponent(limpio + "\n" + pagina) }, t("Compartir por WhatsApp"));
  }

  /// El video de YouTube del evento en el momento en que pasó algo, o "" si no se sabe.
  /// `x`: {vivoSeg: el segundo de la transmisión, videoSeg: el de la grabación}. El vivo del
  /// programa se cuenta desde que se salió al aire; un video fijado por la persona (la grabación
  /// que subió después), desde que se empezó a grabar.
  function enElMinuto(e, x) {
    const yt = (e.vivos || []).find((v) => v.plataforma === "youtube" && /[?&]v=/.test(v.url || ""));
    const hay = (n) => typeof n === "number" && n >= 0;
    if (!yt) return null;
    const seg = yt.enVivo || yt.delVivo ? x.vivoSeg : hay(x.videoSeg) ? x.videoSeg : x.vivoSeg;
    // Unos segundos antes: mejor escuchar el final de lo anterior que perderse el comienzo.
    return hay(seg) ? { url: yt.url + "&t=" + Math.max(0, Math.floor(seg) - 5) + "s", seg: Math.floor(seg) } : null;
  }

  /// Una sección sola, para abrirla aparte o ponerla adentro de otro sitio:
  /// /evento/portada.html?solo=<id de la sección>.
  const sola = /^[\w-]+$/.test(new URLSearchParams(location.search).get("solo") || "") ? new URLSearchParams(location.search).get("solo") : "";
  const enlaceSola = (id) => (window.BAEstatico ? "index.html" : "/evento/portada.html") + "?solo=" + id;
  function dejarSola() {
    const s = document.getElementById(sola);
    if (!s) return;
    document.documentElement.classList.add("sola");
    for (let x = s; x !== document.body; x = x.parentElement)
      for (const y of x.parentElement.children) if (y !== x && !y.matches("[data-sin-clave], script")) y.classList.add("fuera");
    document.body.append(h("p.toda", h("a", { href: window.BAEstatico ? "index.html" : "/", target: "_blank", "data-i18n": "Ver la página completa" }, t("Ver la página completa"))));
  }

  window.Oficio = {
    sola, enlaceSola,
    h, t, llenar, dia, cuando, hoy, instante, mayuscula, alCalendario, guardado, guardar, documento, documentos, ficha, copiable, reloj, repintar, idioma, enElMinuto, compartir,
    pagina(que, alPintar) {
      cajas = que; al = alPintar || null;
      if (sola) dejarSola();
      BAEvento.on(pintar);
      if (!que.corte) setInterval(conexion, 3000); // una página con su propio aviso no lleva los dos
      // Un celular que vuelve de estar bloqueado: se le da tiempo a preguntar de nuevo.
      document.addEventListener("visibilitychange", () => { if (!document.hidden) desde = Date.now() + 8000; });
      setInterval(relojes, 1000);
      setInterval(repintar, 60000); // lo que cambia con la hora (qué fecha ya pasó)
      window.addEventListener("ba-idioma", repintar);
    },
  };
})();
