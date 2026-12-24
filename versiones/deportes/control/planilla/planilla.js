/* /control/planilla/: el partido desde el borde de la cancha. Todo pasa por la herramienta `oficio`
   con las mismas acciones que la ventana, así que lo que se carga acá mueve el marcador, la tabla, la
   llave y la página. No calcula nada: muestra la vista que manda el programa. */
(() => {
  "use strict";
  const llenar = BAi18n.llenar;
  const CADA_MS = 2000;
  let vista = null, ver = "partido", vino = false;
  let pedidos = 0;       // los que están en vuelo: con uno propio pendiente no se pisa la pantalla
  let turno = 0;         // un `ver` que salió antes de una acción trae lo viejo: se descarta
  let pregunta = null;   // {tipo: "gol" | "tarjeta" | "final" | "resultado", …}
  let firma = "";
  let elegido = "";      // el partido que lleva este celular, si se juega en más de una cancha

  // --- Lo que hay -----------------------------------------------------------------------------
  const mio = () => (vista && vista.privado) || {};
  const equipo = (id) => ((vista && vista.equipos) || []).find((e) => e.id === id) || null;
  function partidos() {
    if (!vista) return [];
    const l = [];
    for (const g of vista.grupos || []) for (const p of g.partidos || []) l.push({ ...p, donde: vista.grupos.length > 1 ? g.nombre : "", puedeEmpatar: true });
    for (const r of vista.rondas || []) {
      for (const p of r.idas || []) l.push({ ...p, donde: llenar(t("%1, ida"), r.nombre), puedeEmpatar: true });
      for (const p of r.partidos || []) l.push({ ...p, donde: p.ida ? llenar(t("%1, vuelta"), r.nombre) : r.nombre });
    }
    if (vista.tercero) l.push({ ...vista.tercero, donde: t("Tercer puesto") });
    const clave = (p) => (p.dia || "9999") + " " + (p.hora || "99:99") + " " + String(p.n || 0).padStart(4, "0");
    return l.filter((p) => !p.libre).sort((a, b) => (clave(a) < clave(b) ? -1 : 1));
  }
  const andando = () => partidos().filter((p) => p.estado === "en_juego");
  const elDeAhora = () => { const l = andando(); return l.find((p) => p.id === elegido) || l.find((p) => p.id === vista.enJuego) || l[0] || null; };
  /// Lo que solo tiene un partido andando: {reloj, tiempos, define, extra, tanda, definida, ultimoSet}.
  const vivo = (p) => (p && (mio().enVivo || {})[p.id]) || {};
  const puntos = (p, lado) => (p.puntos ? Number(p.puntos[lado]) || 0 : 0);
  const tantos = (p, lado) => Number(lado === "local" ? p.tantosLocal : p.tantosVisitante) || 0;
  const nombre = (p, lado) => p[lado + "Texto"] || "";
  const corto = (p, l) => (equipo(p[l]) || {}).sigla || nombre(p, l);
  const tramos = (p) => (vivo(p).tiempos || mio().tiempos || []).slice(0, -1);
  function nombreDelTramo(c) {
    const n = Number(String(c)[0]) - 1;
    if (c === "ET") return t("Entretiempo");
    if (c === "PEN") return t("Penales");
    if (/E$/.test(c)) return [t("Primer tiempo extra"), t("Segundo tiempo extra")][n] || c;
    if (/T$/.test(c)) return [t("Primer tiempo"), t("Segundo tiempo")][n] || c;
    if (/C$/.test(c)) return [t("Primer cuarto"), t("Segundo cuarto"), t("Tercer cuarto"), t("Último cuarto")][n] || c;
    return /S$/.test(c) ? llenar(t("Set %1"), n + 1) : c || "";
  }
  // En la vuelta pasa el que gana la suma: lo que cada uno trae de la ida también cuenta.
  const deLaIda = (p, lado) => (p.global ? p.global[lado] - tantos(p, lado) : 0);
  const hayQueDesempatar = (p, l, v) => !p.puedeEmpatar && l + deLaIda(p, "local") === v + deLaIda(p, "visitante");
  const global = (p) => (p.global ? llenar(t("Global: %1 a %2"), p.global.local, p.global.visitante) : "");
  function segundos() {
    const r = vivo(elDeAhora()).reloj;
    return r ? Math.max(0, Math.floor(((r.acumuladoMs || 0) + (r.corre && r.desdeMs > 0 ? BAReloj.ahora() - r.desdeMs : 0)) / 1000)) : 0;
  }

  // --- Hablar con el programa -------------------------------------------------------------------
  function tomar(d) {
    BAReloj.tomar(d);
    vino = true;
    vista = d && d.tipo === "torneo" && d.vista && (d.vista.equipos || []).length ? d.vista : null;
    pintar();
  }
  /// Pide algo. Si no salió, avisa y no cambia nada: un gol sin conexión no queda a medias.
  async function pedir(accion, datos) {
    if (pedidos) return false; // dos toques seguidos no son dos goles
    pedidos++; turno++;
    document.body.classList.add("mandando");
    try {
      tomar(await BA.control.llamar("oficio", { accion, datos: datos || {} }));
      return true;
    } catch (e) {
      if (e.message !== "cancelado") BA.control.avisar(llenar(t("No se anotó: %1"), e.message), true);
      return false;
    } finally {
      pedidos--; turno++;
      document.body.classList.remove("mandando");
    }
  }
  async function mirar() {
    if (pedidos || document.hidden) return;
    const mi = turno;
    try {
      const d = await BA.control.llamar("oficio", { accion: "ver" });
      if (mi === turno && !pedidos) tomar(d);
    } catch (_) { /* vuelve sola con la conexión */ }
  }

  // --- Piezas ---------------------------------------------------------------------------------
  function boton(texto, clase, hace, etiqueta) {
    const b = el("button", clase, texto);
    b.type = "button";
    if (etiqueta) b.setAttribute("aria-label", etiqueta);
    b.addEventListener("click", hace);
    return b;
  }
  const caja = (clase, ...hijos) => { const c = el("div", clase); c.append(...hijos.filter(Boolean)); return c; };
  /// La letra que se lee sobre ese color, igual que en la ventana.
  function sobre(hex) {
    const c = /^#([0-9a-f]{2})([0-9a-f]{2})([0-9a-f]{2})$/i.exec(hex || "");
    if (!c) return "#ffffff";
    const l = c.slice(1).map((x) => parseInt(x, 16) / 255).map((x) => (x <= 0.03928 ? x / 12.92 : ((x + 0.055) / 1.055) ** 2.4));
    return 0.2126 * l[0] + 0.7152 * l[1] + 0.0722 * l[2] > 0.3 ? "#14161a" : "#ffffff";
  }
  function lado(p, l, juega) {
    const sets = mio().porSets === true, e = equipo(p[l]), color = (e && /^#[0-9a-f]{6}$/i.test(e.color) && e.color) || "#3a4252";
    const c = caja("equipo", el("div", "nombre", nombre(p, l)), el("div", "cuenta", juega ? String(sets ? puntos(p, l) : tantos(p, l)) : "–"));
    c.style.setProperty("--camiseta", color);
    c.style.setProperty("--sobre", sobre(color));
    c.style.setProperty("--camiseta-letra", sobre(sobre(color)));
    if (juega && p.tiempo !== "PEN") {
      const vale = mio().vale || [1];
      c.append(caja("sumar", ...vale.map((v) => boton(sets ? t("Punto") : vale.length > 1 ? "+" + v : t("Gol"), "", async () => {
        if (await pedir("tanto", { id: p.id, lado: l, vale: v }) && !sets) {
          const n = ((elDeAhora() || {}).tantos || []).length;
          if (n) preguntar({ tipo: "gol", id: p.id, lado: l, cual: n - 1 });
        }
      }, llenar(t("Sumar %1 a %2"), v, nombre(p, l)))),
        (sets ? puntos(p, l) : tantos(p, l)) > 0 ? boton("−", "resta", () => pedir("quitar_tanto", { id: p.id, lado: l }), llenar(t("Quitarle el último a %1"), nombre(p, l))) : null));
    }
    return c;
  }
  function preguntar(x) { pregunta = x; pintar(true); scrollTo(0, 0); }
  function cerrar() { pregunta = null; pintar(true); }

  /// Quién hizo el gol o para quién es la tarjeta. El gol ya está puesto: se puede no contestar.
  function quienFue(p) {
    const esGol = pregunta.tipo === "gol", l = pregunta.lado, x = pregunta;
    const plantel = (mio().jugadores || {})[p[l]] || [];
    const es = async (datos) => {
      const repite = !esGol && x.color === "amarilla" && datos.quien && ((mio().tarjetas || {})[p.id] || []).some((k) => k.lado === l && k.color === "amarilla" && k.quien === datos.quien);
      const ok = esGol ? await pedir("quien", { id: x.id, cual: x.cual, ...datos })
                       : await pedir("tarjeta", { id: x.id, lado: l, color: x.color, ...datos });
      if (!ok) return;
      cerrar();
      if (repite) BA.control.avisar(llenar(t("Es la segunda amarilla de %1: si el árbitro lo echó, cargá también la roja."), datos.quien));
    };
    const c = caja("pregunta panel", el("h2", "", llenar(esGol ? t("¿Quién lo hizo? %1") : x.color === "roja" ? t("¿Roja para quién? %1") : t("¿Amarilla para quién? %1"), nombre(p, l))));
    if (plantel.length)
      c.append(caja("planteles", ...plantel.map((j) => {
        const b = boton("", "", () => es({ quien: String(j.numero || j.nombre) }));
        b.append(el("b", "", String(j.numero || "·")), el("span", "", j.nombre || ""));
        return b;
      })));
    else {
      const f = el("form"), i = el("input");
      i.type = "text"; i.maxLength = 60; i.placeholder = t("Número o nombre"); i.setAttribute("aria-label", t("Número o nombre"));
      const b = el("button", "", t("Listo"));
      f.append(i, b);
      f.addEventListener("submit", (ev) => { ev.preventDefault(); if (i.value.trim()) es({ quien: i.value.trim() }); });
      c.append(f);
    }
    c.append(esGol
      ? caja("dos", (mio().vale || [1]).length === 1 ? boton(t("En contra"), "", () => es({ tipo: "en_contra" })) : null, boton(t("Dejar sin nombre"), "", cerrar))
      : caja("dos", boton(t("No sé"), "", () => es({})), boton(t("Cancelar"), "", cerrar)));
    return c;
  }

  function contador(quien, valor, cambia) {
    const o = el("output", "", String(valor));
    const mover = (d) => { valor = Math.min(999, Math.max(0, valor + d)); o.textContent = valor; cambia(valor); };
    return caja("contador", el("span", "quien", quien), boton("−", "", () => mover(-1), llenar(t("Uno menos para %1"), quien)), o,
                boton("+", "", () => mover(1), llenar(t("Uno más para %1"), quien)));
  }
  /// Terminar el que se juega, o cargar o corregir el de otra cancha.
  function cerrarPartido(p) {
    const x = pregunta, carga = x.tipo === "resultado";
    const c = caja("pregunta panel", el("h2", "", carga ? nombre(p, "local") + " - " + nombre(p, "visitante")
      : mio().porSets ? t("¿Terminó el partido?") : llenar(t("¿Terminó %1?"), nombre(p, "local") + " " + tantos(p, "local") + " - " + tantos(p, "visitante") + " " + nombre(p, "visitante"))));
    const si = boton(carga ? t("Guardar el resultado") : t("Sí, terminó"), "fuerte", async () => {
      const datos = { id: p.id };
      if (carga && !x.seguro && (p.estado === "en_juego" || (p.estado === "pendiente" && !x.l && !x.v))) {
        x.seguro = true;
        si.textContent = p.estado === "en_juego" ? t("Sí, terminó") : t("Sí, salió 0 a 0");
        return;
      }
      if (carga) Object.assign(datos, { tantosLocal: x.l, tantosVisitante: x.v });
      if (empata()) Object.assign(datos, { penalesLocal: x.pl, penalesVisitante: x.pv });
      if (carga ? await pedir("resultado", datos) : await pedir("terminar", datos)) cerrar();
    });
    const empata = () => (carga ? hayQueDesempatar(p, x.l, x.v) : false);
    const pen = caja("pregunta", el("p", "suave", t("Empataron y uno tiene que pasar. ¿Cómo salieron los penales?")),
      contador(nombre(p, "local"), x.pl, (v) => { x.pl = v; revisar(); }), contador(nombre(p, "visitante"), x.pv, (v) => { x.pv = v; revisar(); }));
    const revisar = () => { pen.classList.toggle("oculto", !empata()); si.disabled = empata() && x.pl === x.pv; };
    if (carga)
      c.append(contador(nombre(p, "local"), x.l, (v) => { x.l = v; revisar(); }), contador(nombre(p, "visitante"), x.v, (v) => { x.v = v; revisar(); }));
    c.append(pen, si);
    if (carga && p.estado === "pendiente")
      c.append(boton(t("Empieza ahora: llevarlo desde acá"), "", async () => {
        const otra = !!vista.enJuego;
        if (await pedir("jugar", otra ? { id: p.id, otraCancha: true } : { id: p.id, arranca: true })) { elegido = p.id; ir("partido"); }
      }));
    c.append(boton(carga ? t("Cancelar") : t("Todavía no"), "", cerrar));
    revisar();
    return c;
  }

  // --- Las dos vistas -----------------------------------------------------------------------------
  function elPartido() {
    const p = elDeAhora(), prox = !p && mio().proximo ? partidos().find((q) => q.id === mio().proximo) : null;
    if (!p && !prox) return [el("p", "nada", t("No quedan partidos por jugar.")), deshacer()];
    const q = p || prox, w = vivo(p), tr = tramos(p), sets = mio().porSets === true, i = p ? tr.indexOf(p.tiempo) : -1, descanso = tr[i] === "ET";
    const otros = p ? andando() : [];
    const r = [otros.length > 1 ? caja("canchas", ...otros.map((o) => boton(corto(o, "local") + " - " + corto(o, "visitante"), o.id === p.id ? "elegida" : "", () => { elegido = o.id; pintar(true); }))) : null,
               el("p", "donde", (p ? [nombreDelTramo(p.tiempo), sets ? llenar(t("Sets: %1 a %2"), tantos(p, "local"), tantos(p, "visitante")) : "", q.donde, q.lugar] : [t("Sigue"), q.donde, q.hora, q.lugar]).concat(global(q)).filter(Boolean).join(" · ")),
               caja("lados", lado(q, "local", !!p), lado(q, "visitante", !!p))];
    if (!p) return [...r, boton(t("Empezar el partido"), "fuerte", () => pedir("siguiente", { arranca: true })), deshacer()];
    if (p.tiempo === "PEN") return [...r, laTanda(p, w), boton(t("Terminar el partido"), "fuerte" + (w.definida ? "" : " oculto"), () => preguntar({ tipo: "final", id: p.id })), deshacer()];
    if (mio().minutos > 0 && i >= 0 && !descanso) {
      const corre = !!(w.reloj && w.reloj.corre), h = el("span", "hora", mmss(segundos()));
      h.id = "hora";
      r.push(caja("reloj", h, boton("−1", "", () => pedir("reloj", { id: p.id, sumaSeg: -60 }), t("Un minuto menos")),
                  boton("+1", "", () => pedir("reloj", { id: p.id, sumaSeg: 60 }), t("Un minuto más")),
                  boton(corre ? t("Parar") : t("Seguir"), "", () => pedir("reloj", { id: p.id, corre: !corre }))));
    }
    const suyas = (mio().tarjetas || {})[p.id] || [];
    const tarjeta = (l, color) => boton(String(suyas.filter((x) => x.lado === l && x.color === color).length || "+"), color,
      () => preguntar({ tipo: "tarjeta", id: p.id, lado: l, color }), llenar(color === "roja" ? t("Roja para %1") : t("Amarilla para %1"), nombre(p, l)));
    r.push(caja("tarjetas", caja("", tarjeta("local", "amarilla"), tarjeta("local", "roja")), caja("", tarjeta("visitante", "amarilla"), tarjeta("visitante", "roja"))));
    const sigue = sets && w.ultimoSet ? null : tr[i + 1];
    if (!sigue && w.define)
      return [...r, el("p", "donde", t("Van empatados y uno tiene que pasar. ¿Cómo se define?")),
              caja("dos", w.extra ? boton(t("Tiempo extra"), "fuerte", () => pedir("tiempo", { id: p.id, tiempo: w.extra })) : null,
                   boton(t("Penales"), "fuerte", () => pedir("tiempo", { id: p.id, tiempo: "PEN" }))), deshacer()];
    r.push(boton(sigue ? nombreDelTramo(sigue) : t("Terminar el partido"), "fuerte",
      () => (!sigue ? preguntar({ tipo: "final", id: p.id })
        : sets && puntos(p, "local") === puntos(p, "visitante") ? BA.control.avisar(t("Este set va empatado: cargá los puntos antes de pasar al otro."), true)
        : pedir("tiempo", { id: p.id, tiempo: sigue }))));
    r.push(deshacer());
    return r;
  }
  /// Los penales, uno por toque: «Gol» o «Erró».
  function laTanda(p, w) {
    const tiros = w.tanda || [];
    const de = (l) => {
      const suyos = tiros.filter((x) => x.lado === l), fila = el("span", "tiros", "");
      for (let i = 0; i < Math.max(5, suyos.length); i++) fila.append(el("i", !suyos[i] ? "" : suyos[i].gol ? "gol" : "erro", suyos[i] && !suyos[i].gol ? "✕" : ""));
      fila.setAttribute("aria-label", llenar(t("%1 convertidos de %2"), suyos.filter((x) => x.gol).length, suyos.length));
      const tira = (gol) => boton(gol ? t("Gol") : t("Erró"), "", () => pedir("penal", { id: p.id, lado: l, gol }), llenar(gol ? t("Penal convertido de %1") : t("Penal errado de %1"), nombre(p, l)));
      return caja("tanda", caja("quien", el("b", "", nombre(p, l)), fila), w.definida ? null : caja("dos", tira(true), tira(false)));
    };
    return caja("pregunta panel", el("h2", "", llenar(t("Penales: %1 a %2"), tiros.filter((x) => x.lado === "local" && x.gol).length, tiros.filter((x) => x.lado === "visitante" && x.gol).length)), de("local"), de("visitante"));
  }
  // Antes del primer partido, lo último es de quien arma en la notebook: desde acá no se deshace.
  const deshacer = () => (mio().puedeDeshacer && (vista.enJuego || mio().jugados > 0) ? boton("↶ " + (((mio().pasos || [])[0] || {}).que ? llenar(t("Deshacer %1"), mio().pasos[0].que) : t("Deshacer lo último")), "", () => { pregunta = null; pedir("deshacer"); }) : null);

  function losPartidos() {
    const l = el("div", "partidos");
    let dia = null;
    for (const p of partidos()) {
      if ((p.dia || "") !== dia) {
        dia = p.dia || "";
        const [a, m, d] = dia.split("-").map(Number);
        if (d) l.append(el("h2", "", new Date(a, m - 1, d).toLocaleDateString(BAi18n.idioma || undefined, { weekday: "long", day: "numeric", month: "long" })));
      }
      const jugado = p.estado !== "pendiente", ahora = p.estado === "en_juego";
      const b = boton("", ahora ? "ahora" : "", () => (ahora ? (elegido = p.id, ir("partido"))
        : preguntar({ tipo: "resultado", id: p.id, l: tantos(p, "local"), v: tantos(p, "visitante"), pl: (p.penales || {}).local || 0, pv: (p.penales || {}).visitante || 0 })));
      b.disabled = !p.local || !p.visitante;
      b.append(el("span", "de" + (p.ganador === "local" ? " gano" : ""), nombre(p, "local")),
               el("span", "va", jugado ? tantos(p, "local") + " - " + tantos(p, "visitante") : p.hora || t("vs.")),
               el("span", "a" + (p.ganador === "visitante" ? " gano" : ""), nombre(p, "visitante")));
      const mas = [ahora ? t("Ahora") + (p.minuto ? " " + p.minuto + "’" : "") : "", p.donde, jugado ? global(p) : "", p.penales ? llenar(t("Penales: %1 a %2"), p.penales.local, p.penales.visitante) : "", p.motivo, p.lugar].filter(Boolean).join(" · ");
      if (mas) b.append(el("span", "mas", mas));
      l.append(b);
    }
    return [el("p", "donde", t("Tocá un partido para llevarlo, cargar su resultado o corregirlo.")), l];
  }

  function ir(a) {
    ver = a; pregunta = null;
    for (const b of $("solapas").children) b.setAttribute("aria-pressed", b.dataset.ver === a ? "true" : "false");
    pintar(true);
    scrollTo(0, 0);
  }

  /// Se vuelve a armar solo si cambió algo: si no, un toque caería sobre un botón que ya no está.
  function pintar(igual) {
    if (!vino) return;
    const p = pregunta ? partidos().find((x) => x.id === pregunta.id) : null;
    // La pregunta quedó vieja: el partido terminó o se deshizo desde la notebook.
    if (pregunta && (!p || (pregunta.tipo !== "resultado" && p.estado !== "en_juego") || (pregunta.tipo === "gol" && (p.tantos || []).length <= pregunta.cual))) { pregunta = null; igual = true; }
    const nueva = JSON.stringify([vista, ver]);
    if (!igual && (nueva === firma || (pregunta && pregunta.tipo !== "final"))) return;
    firma = nueva;
    const m = $("planilla");
    m.className = "planilla" + (vista && ver === "partido" && !pregunta && elDeAhora() ? " juega" : "");
    $("solapas").classList.toggle("oculto", !vista);
    m.replaceChildren(...(!vista ? [el("p", "nada", t("Todavía no hay partidos. Cargá los equipos en la notebook y aparecen acá."))]
      : pregunta ? [pregunta.tipo === "gol" || pregunta.tipo === "tarjeta" ? quienFue(p) : cerrarPartido(p)]
      : ver === "partido" ? elPartido() : losPartidos()).filter(Boolean));
  }

  // Que la pantalla no se apague en el medio del partido, si el celular lo permite.
  async function despierta() { try { await navigator.wakeLock.request("screen"); } catch (_) {} }

  $("solapas").addEventListener("click", (ev) => { const b = ev.target.closest("[data-ver]"); if (b) ir(b.dataset.ver); });
  document.addEventListener("visibilitychange", () => { if (!document.hidden) { mirar(); despierta(); } });
  addEventListener("ba-idioma", () => pintar(true));
  setInterval(mirar, CADA_MS);
  setInterval(() => { const h = $("hora"); if (h) h.textContent = mmss(segundos()); }, 500);
  BA.conexion.arrancar({ alListo() { mirar(); despierta(); } });
})();
