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
  // El partido que lleva este celular. Se recuerda al recargar la página (o si el teléfono la descarta): el
  // de la cancha 2 no pasa solo al de la cancha 1.
  const GUARDA = "ba-planilla-partido";
  let elegido = (() => { try { return localStorage.getItem(GUARDA) || ""; } catch (_) { return ""; } })();
  function elegir(id) {
    elegido = id || "";
    try { if (elegido) localStorage.setItem(GUARDA, elegido); else localStorage.removeItem(GUARDA); } catch (_) {}
  }
  /// Lo que se mandó y no se supo si llegó (se cortó la red antes de la respuesta): {accion, datos, clave, que}.
  let dudoso = null;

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
  /// El partido de este celular. Si el suyo dejó de jugarse, ninguno: no salta solo a otro. Si se juega uno
  /// solo y no eligió, ese.
  function elDeAhora() {
    const l = andando();
    if (elegido) return l.find((p) => p.id === elegido) || null;
    if (l.length === 1) { elegir(l[0].id); return l[0]; }
    return null;
  }
  /// El suyo, si dejó de jugarse (terminó, se suspendió o se deshizo desde la computadora).
  const elQueDejo = () => (elegido && !andando().some((p) => p.id === elegido) ? partidos().find((p) => p.id === elegido) || { id: elegido } : null);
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
  /// Con esos tantos, ¿se cargan penales? Solo en los deportes que se definen así (en básquet es otro
  /// suplementario, el vóley no empata), y en uno sin jugar recién cuando se cargó algo.
  const hayQueDesempatar = (p, l, v, cargado) => (mio().desempate || "penales") === "penales" && !p.puedeEmpatar
    && (cargado || p.estado !== "pendiente" || p.empezado === true) && l + deLaIda(p, "local") === v + deLaIda(p, "visitante");
  /// Las tarjetas del deporte. En básquet no hay.
  const colores = () => mio().colores || ["amarilla", "roja"];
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
  const ESPERA_MS = 5000;
  const numero = () => Date.now().toString(36) + Math.random().toString(36).slice(2, 7);
  /// Pide algo. Cada pedido lleva un número propio: si se manda otra vez el mismo (porque no se supo si
  /// llegó), el programa no lo cuenta dos veces. Si no salió, lo dice; si no se sabe, también.
  async function pedir(accion, datos, que) {
    // Dos toques seguidos no son dos goles, pero el segundo no se pierde en silencio.
    if (pedidos) { BA.control.avisar(t("Todavía no contestó lo anterior: esperá un momento y volvé a tocar."), true); return false; }
    const d = { ...(datos || {}) };
    const clave = accion + " " + JSON.stringify(d);
    // El mismo botón otra vez, después de un corte: es el mismo pedido.
    d.pedido = dudoso && dudoso.clave === clave ? dudoso.datos.pedido : numero();
    pedidos++; turno++;
    document.body.classList.add("mandando");
    const lento = setTimeout(() => { document.body.classList.add("sin-respuesta"); BA.control.avisar(t("La computadora no contesta. Si sigue así, acercate al wifi o revisá la conexión."), true); }, ESPERA_MS);
    try {
      tomar(await BA.control.llamar("oficio", { accion, datos: d }));
      if (dudoso && dudoso.clave === clave) dudoso = null;
      return true;
    } catch (e) {
      if (e.message === t("se cortó la conexión")) {
        // Pudo haber llegado: se dice así, y el que vuelve a tocar manda el mismo número.
        dudoso = { accion, datos: d, clave, que: que || "" };
        pintar(true);
      } else if (e.message !== "cancelado") BA.control.avisar(llenar(t("No se anotó: %1"), e.message), true);
      return false;
    } finally {
      clearTimeout(lento);
      pedidos--; turno++;
      document.body.classList.remove("mandando", "sin-respuesta");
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
        if (await pedir("tanto", { id: p.id, lado: l, vale: v }, llenar(t("el gol de %1"), nombre(p, l))) && !sets) {
          // «¿Quién lo hizo?» va a este gol, por su número, aunque en el medio se cargue otro.
          const suyo = (partidos().find((q) => q.id === p.id) || {}).tantos || [];
          const g = suyo.filter((x) => x.lado === l).pop();
          if (g && g.id) preguntar({ tipo: "gol", id: p.id, lado: l, tanto: g.id });
        }
      }, llenar(t("Sumar %1 a %2"), v, nombre(p, l)))),
        (sets ? puntos(p, l) : tantos(p, l)) > 0 ? boton("−", "resta", () => pedir("quitar_tanto", { id: p.id, lado: l }, llenar(t("quitarle un gol a %1"), nombre(p, l))), llenar(t("Quitarle el último a %1"), nombre(p, l))) : null));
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
      const ok = esGol ? await pedir("quien", { id: x.id, tanto: x.tanto, ...datos })
                       : await pedir("tarjeta", { id: x.id, lado: l, color: x.color, ...datos }, t("la tarjeta"));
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
    // Las que ya tiene ese equipo de ese color: una mal cargada se quita acá.
    const ya = esGol ? [] : ((mio().tarjetas || {})[p.id] || []).filter((k) => k.lado === l && k.color === x.color && k.id);
    if (ya.length)
      c.append(el("p", "suave", t("¿Alguna está mal? Tocala para quitarla.")),
        caja("planteles", ...ya.map((k) => boton("✕ " + (k.nombre || k.quien || t("Sin nombre")) + (k.minuto ? " · " + k.minuto + "’" : ""), "", async () => {
          if (await pedir("quitar_tarjeta", { id: p.id, tarjeta: k.id })) cerrar();
        }, llenar(t("Quitar la tarjeta de %1"), k.nombre || k.quien || nombre(p, l))))));
    return c;
  }

  function contador(quien, valor, cambia) {
    const o = el("output", "", String(valor));
    const mover = (d) => { valor = Math.min(999, Math.max(0, valor + d)); o.textContent = valor; cambia(valor); };
    return caja("contador", el("span", "quien", quien), boton("−", "", () => mover(-1), llenar(t("Uno menos para %1"), quien)), o,
                boton("+", "", () => mover(1), llenar(t("Uno más para %1"), quien)));
  }
  /// El resultado de un partido tal como está, para notar si llegó otro mientras se lo corregía.
  const huella = (p) => JSON.stringify([p.estado, tantos(p, "local"), tantos(p, "visitante"), p.penales || null]);
  const valores = (p) => ({ l: tantos(p, "local"), v: tantos(p, "visitante"), pl: (p.penales || {}).local || 0, pv: (p.penales || {}).visitante || 0 });
  /// Terminar el que se juega, o cargar o corregir el de otra cancha.
  function cerrarPartido(p) {
    const x = pregunta, carga = x.tipo === "resultado";
    // Llegó otro resultado (desde la notebook, el asistente u otro celular) después de que empezó a corregir.
    const cambio = carga && x.toco && x.vio !== huella(p);
    // Cero a cero: en uno sin jugar, o pisando un resultado que tenía tantos. Se mira al tocar, con lo que quedó.
    const aCero = () => carga && !x.l && !x.v && (p.estado === "pendiente" || tantos(p, "local") + tantos(p, "visitante") > 0);
    const c = caja("pregunta panel", el("h2", "", carga ? nombre(p, "local") + " - " + nombre(p, "visitante")
      : mio().porSets ? t("¿Terminó el partido?") : llenar(t("¿Terminó %1?"), nombre(p, "local") + " " + tantos(p, "local") + " - " + tantos(p, "visitante") + " " + nombre(p, "visitante"))));
    const si = boton(carga ? t("Guardar el resultado") : t("Sí, terminó"), "fuerte", async () => {
      const datos = { id: p.id };
      if (carga && !x.seguro && (p.estado === "en_juego" || cambio || aCero())) {
        x.seguro = true;
        si.textContent = cambio ? t("Sí, guardar el mío") : p.estado === "en_juego" ? t("Sí, terminó") : t("Sí, salió 0 a 0");
        revisar();
        return;
      }
      if (carga) Object.assign(datos, { tantosLocal: x.l, tantosVisitante: x.v });
      if (empata()) Object.assign(datos, { penalesLocal: x.pl, penalesVisitante: x.pv });
      if (carga ? await pedir("resultado", datos) : await pedir("terminar", datos)) cerrar();
    });
    const empata = () => (carga ? hayQueDesempatar(p, x.l, x.v, x.toco || x.seguro) : false);
    const pen = caja("pregunta", el("p", "suave", t("Empataron y uno tiene que pasar. ¿Cómo salieron los penales?")),
      contador(nombre(p, "local"), x.pl, (v) => { x.pl = v; x.toco = true; revisar(); }), contador(nombre(p, "visitante"), x.pv, (v) => { x.pv = v; x.toco = true; revisar(); }));
    const revisar = () => { pen.classList.toggle("oculto", !empata()); si.disabled = empata() && x.pl === x.pv; };
    if (carga)
      c.append(contador(nombre(p, "local"), x.l, (v) => { x.l = v; x.toco = true; x.seguro = false; revisar(); }), contador(nombre(p, "visitante"), x.v, (v) => { x.v = v; x.toco = true; x.seguro = false; revisar(); }));
    if (cambio) c.append(el("p", "suave", llenar(t("Mientras lo cargabas, llegó otro resultado: %1. Si guardás, queda el tuyo."), tantos(p, "local") + " - " + tantos(p, "visitante"))));
    c.append(pen, si);
    if (carga && p.estado === "pendiente")
      c.append(boton(t("Empieza ahora: llevarlo desde acá"), "", async () => {
        const otra = !!vista.enJuego;
        if (await pedir("jugar", otra ? { id: p.id, otraCancha: true } : { id: p.id, arranca: true })) { elegir(p.id); ir("partido"); }
      }));
    c.append(boton(carga ? t("Cancelar") : t("Todavía no"), "", cerrar));
    revisar();
    return c;
  }

  // --- Las dos vistas -----------------------------------------------------------------------------
  /// Para elegir cuál llevar, entre los que se juegan.
  const entre = (l) => caja("canchas", ...l.map((o) => boton(corto(o, "local") + " - " + corto(o, "visitante") + (o.lugar ? " · " + o.lugar : ""), "", () => { elegir(o.id); pintar(true); })));
  const empezar = async () => { elegir(""); if (await pedir("siguiente", { arranca: true })) elegir(vista.enJuego || ""); pintar(true); };
  /// El suyo dejó de jugarse: se dice, y se elige qué sigue. Nunca se pasa solo a otro partido.
  function dejo(f) {
    const l = andando(), q = f.local !== undefined ? f : null;
    const r = [el("p", "donde", q && q.estado === "final"
      ? llenar(t("Terminó: %1"), nombre(q, "local") + " " + tantos(q, "local") + " - " + tantos(q, "visitante") + " " + nombre(q, "visitante"))
      : t("El partido que llevabas ya no se está jugando."))];
    if (q && q.estado === "final" && q.penales) r.push(el("p", "donde", llenar(t("Penales: %1 a %2"), q.penales.local, q.penales.visitante)));
    if (l.length) r.push(el("p", "donde", t("¿Cuál llevás ahora?")), entre(l));
    else if (mio().proximo) r.push(boton(t("Empezar el próximo"), "fuerte", empezar));
    r.push(boton(t("Elegir otro en «Resultados»"), "", () => { elegir(""); ir("todos"); }), deshacer());
    return r;
  }
  function elPartido() {
    const p = elDeAhora(), fue = !p ? elQueDejo() : null;
    if (fue) return dejo(fue);
    if (!p && andando().length > 1) return [el("p", "donde", t("Se juegan varios. ¿Cuál llevás desde este celular?")), entre(andando()), deshacer()];
    const prox = !p && mio().proximo ? partidos().find((q) => q.id === mio().proximo) : null;
    if (!p && !prox) return [el("p", "nada", t("No quedan partidos por jugar.")), deshacer()];
    const q = p || prox, w = vivo(p), tr = tramos(p), sets = mio().porSets === true, i = p ? tr.indexOf(p.tiempo) : -1, descanso = tr[i] === "ET";
    const otros = p ? andando() : [];
    const r = [otros.length > 1 ? caja("canchas", ...otros.map((o) => boton(corto(o, "local") + " - " + corto(o, "visitante"), o.id === p.id ? "elegida" : "", () => { elegir(o.id); pintar(true); }))) : null,
               el("p", "donde", (p ? [nombreDelTramo(p.tiempo), sets ? llenar(t("Sets: %1 a %2"), tantos(p, "local"), tantos(p, "visitante")) : "", q.donde, q.lugar] : [t("Sigue"), q.donde, q.hora, q.lugar]).concat(global(q)).filter(Boolean).join(" · ")),
               caja("lados", lado(q, "local", !!p), lado(q, "visitante", !!p))];
    if (!p) return [...r, boton(t("Empezar el partido"), "fuerte", empezar), deshacer()];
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
    const de = (l) => caja("", ...["amarilla", "roja"].filter((c) => colores().includes(c)).map((c) => tarjeta(l, c)));
    if (colores().some((c) => c === "amarilla" || c === "roja")) r.push(caja("tarjetas", de("local"), de("visitante")));
    const sigue = sets && w.ultimoSet ? null : tr[i + 1];
    if (!sigue && w.define)
      return [...r, el("p", "donde", t("Van empatados y uno tiene que pasar. ¿Cómo se define?")),
              caja("dos", w.extra ? boton(t("Tiempo extra"), "fuerte", () => pedir("tiempo", { id: p.id, tiempo: w.extra })) : null,
                   w.penales === false ? null : boton(t("Penales"), "fuerte", () => pedir("tiempo", { id: p.id, tiempo: "PEN" }))), deshacer()];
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
      for (let i = 0; i < Math.max(mio().tiros || 5, suyos.length); i++) fila.append(el("i", !suyos[i] ? "" : suyos[i].gol ? "gol" : "erro", suyos[i] && !suyos[i].gol ? "✕" : ""));
      fila.setAttribute("aria-label", llenar(t("%1 convertidos de %2"), suyos.filter((x) => x.gol).length, suyos.length));
      const tira = (gol) => boton(gol ? t("Gol") : t("Erró"), "", () => pedir("penal", { id: p.id, lado: l, gol }, t("el penal")), llenar(gol ? t("Penal convertido de %1") : t("Penal errado de %1"), nombre(p, l)));
      return caja("tanda", caja("quien", el("b", "", nombre(p, l)), fila), w.definida ? null : caja("dos", tira(true), tira(false)));
    };
    return caja("pregunta panel", el("h2", "", llenar(t("Penales: %1 a %2"), tiros.filter((x) => x.lado === "local" && x.gol).length, tiros.filter((x) => x.lado === "visitante" && x.gol).length)), de("local"), de("visitante"));
  }
  // Desde acá se deshace solo lo que este celular también puede hacer: lo del partido. Lo de la notebook (los
  // equipos, mostrar los nombres, el armado) se deshace allá, y el programa tampoco lo acepta desde acá.
  const DEL_PARTIDO = ["tanto", "quitar_tanto", "tarjeta", "quitar_tarjeta", "quien", "reloj", "tiempo", "penal", "terminar", "resultado", "jugar", "siguiente"];
  function deshacer() {
    const u = (mio().pasos || [])[0];
    if (!mio().puedeDeshacer || !u || !DEL_PARTIDO.includes(u.accion)) return null;
    return boton("↶ " + (u.que ? llenar(t("Deshacer %1"), u.que) : t("Deshacer lo último")), "", () => { pregunta = null; pedir("deshacer", { paso: u.id }); });
  }
  /// Se cortó la red después de mandar algo: no se sabe si llegó. Se dice arriba, con qué hacer.
  function laDuda() {
    if (!dudoso) return null;
    return caja("pregunta panel duda",
      el("p", "", dudoso.que ? llenar(t("Se cortó la conexión y no se sabe si se anotó %1. Mirá el marcador antes de tocar de nuevo."), dudoso.que)
                             : t("Se cortó la conexión y no se sabe si se anotó lo último. Mirá el marcador antes de tocar de nuevo.")),
      caja("dos", boton(t("No está: mandarlo de nuevo"), "", () => pedir(dudoso.accion, (({ pedido, ...x }) => x)(dudoso.datos), dudoso.que)),
                  boton(t("Ya está"), "", () => { dudoso = null; pintar(true); })));
  }

  function losPartidos() {
    const l = el("div", "partidos");
    let dia = null;
    for (const p of partidos()) {
      if ((p.dia || "") !== dia) {
        dia = p.dia || "";
        const [a, m, d] = dia.split("-").map(Number);
        if (d) l.append(el("h2", "", new Date(a, m - 1, d).toLocaleDateString(BAi18n.idioma || undefined, { weekday: "long", day: "numeric", month: "long" })));
      }
      // Un suspendido con algo jugado muestra cómo quedó.
      const jugado = p.estado !== "pendiente" || p.empezado === true, ahora = p.estado === "en_juego";
      const b = boton("", ahora ? "ahora" : "", () => (ahora ? (elegir(p.id), ir("partido"))
        : preguntar({ tipo: "resultado", id: p.id, ...valores(p), vio: huella(p), pintada: huella(p), equipos: nombre(p, "local") + "|" + nombre(p, "visitante") })));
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
    // La pregunta quedó vieja: el partido terminó, o el gol se quitó o se deshizo desde la notebook.
    if (pregunta && (!p || (pregunta.tipo !== "resultado" && p.estado !== "en_juego") || (pregunta.tipo === "gol" && !(p.tantos || []).some((g) => g.id === pregunta.tanto)))) { pregunta = null; igual = true; }
    // Corrigiendo un resultado: si se armó otro torneo (los ids se repiten) se cierra; si el resultado cambió y no
    // tocó nada, los números lo siguen; si ya tocó, se le avisa antes de guardar.
    if (pregunta && pregunta.tipo === "resultado" && p) {
      if (pregunta.equipos !== nombre(p, "local") + "|" + nombre(p, "visitante")) { pregunta = null; igual = true; }
      else if (huella(p) !== pregunta.pintada) {
        pregunta.pintada = huella(p); pregunta.seguro = false; igual = true;
        if (!pregunta.toco) Object.assign(pregunta, valores(p), { vio: pregunta.pintada });
      }
    }
    const nueva = JSON.stringify([vista, ver, !!dudoso]);
    if (!igual && (nueva === firma || (pregunta && pregunta.tipo !== "final"))) return;
    firma = nueva;
    const m = $("planilla");
    m.className = "planilla" + (vista && ver === "partido" && !pregunta && elDeAhora() ? " juega" : "");
    $("solapas").classList.toggle("oculto", !vista);
    m.replaceChildren(...(!vista ? [el("p", "nada", t("Todavía no hay partidos. Cargá los equipos en la notebook y aparecen acá."))]
      : [laDuda(), ...(pregunta ? [pregunta.tipo === "gol" || pregunta.tipo === "tarjeta" ? quienFue(p) : cerrarPartido(p)]
      : ver === "partido" ? elPartido() : losPartidos())]).filter(Boolean));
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
