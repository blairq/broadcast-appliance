// El mostrador (index.html): pregunta la cartelera al programa y la cambia. No guarda nada: si dos
// personas tocan a la vez, manda lo que dice el programa.
(() => {
  "use strict";
  const C = window.Cartelera;
  const PREGUNTA_MS = 2000, DESHACER_MS = 8000;
  const vista = $("vista"), hoja = $("hoja");
  // El signo no se separa del número al final de un renglón: «$ 3.200».
  const llenar = (s, ...v) => BAi18n.llenar(s, ...v).replace(/\$ (?=\d)/g, "$\u00a0");
  const guardado = (k) => { try { return localStorage.getItem("mostrador-" + k) || ""; } catch (_) { return ""; } };
  const guardar = (k, v) => { try { localStorage.setItem("mostrador-" + k, v); } catch (_) { /* privado */ } };

  let datos = null;                  // la vista de la cartelera, con lo privado
  let lugar = { huso: "", ahora: 0, listo: false }; // lo del evento: el huso y la diferencia con el reloj del local
  let solapa = guardado("solapa") || "precios", puesto = guardado("puesto"), busca = "", firma = "";
  const ahora = () => Date.now() + lugar.ahora;

  // --- Hablar con el programa ----------------------------------------------------------------
  const poner = (r) => { datos = r && r.vista ? r.vista : r; pintar(); };
  async function preguntar() {
    if (document.visibilityState === "visible") {
      try { poner(await BA.control.llamar("oficio", { accion: "ver" })); } catch (_) { /* la conexión ya lo dice arriba */ }
    }
    setTimeout(preguntar, PREGUNTA_MS);
  }
  /// Hace algo y muestra qué pasó. Devuelve "" o el error.
  async function hacer(accion, args, hecho) {
    const antes = datos ? datos.privado.volverMs : 0;
    try {
      const r = await BA.control.llamar("oficio", { accion, datos: args || {} });
      if (r && r.error) return r.error;
      if (navigator.vibrate) navigator.vibrate(20);
      poner(await BA.control.llamar("oficio", { accion: "ver" }));
      const texto = typeof hecho === "function" ? hecho() : hecho;
      if (texto) avisar(texto, datos.privado.volverMs > antes); // si no cambió nada, no hay qué deshacer
      return "";
    } catch (e) { return e.message; }
  }
  /// Lo mismo, para un botón suelto: el error va al aviso.
  const tocar = async (accion, args, hecho) => { const e = await hacer(accion, args, hecho); if (e) BA.control.avisar(e, true); };

  let reloj = 0, deshaceEse = {};
  function avisar(texto, seDeshace) {
    const h = $("hecho");
    h.firstElementChild.textContent = texto;
    h.lastElementChild.hidden = !seDeshace;
    if (seDeshace) deshaceEse = { ms: datos.privado.volverMs, que: datos.privado.volver };
    h.hidden = false;
    clearTimeout(reloj);
    reloj = setTimeout(() => { h.hidden = true; }, DESHACER_MS);
  }
  $("hecho").lastElementChild.addEventListener("click", () => {
    $("hecho").hidden = true;
    hacer("volver", deshaceEse).then((e) => BA.control.avisar(e || t("Quedó como estaba"), !!e));
  });
  /// Lo último que se cambió, con su nombre: sigue ahí cuando el cartel de arriba ya se fue. Los turnos no entran.
  const deshacer = () => (datos.privado.volver ? [boton(llenar(t("Deshacer: %1"), datos.privado.volver), () => hacer("volver").then((e) => BA.control.avisar(e || t("Quedó como estaba"), !!e)), "mas")] : []);

  async function delLugar() {
    try {
      const e = await (await fetch("/api/v1/evento", { cache: "no-store" })).json();
      lugar = { huso: e.huso || "", ahora: e.ahoraMs ? e.ahoraMs - Date.now() : 0, listo: true };
      if (e.nombre) $("lugar").textContent = e.nombre;
      if (e.tema) document.body.dataset.local = e.tema;
      const m = document.querySelector('meta[name="theme-color"]') || document.head.appendChild(Object.assign(document.createElement("meta"), { name: "theme-color" }));
      m.content = getComputedStyle(document.body).getPropertyValue("--principal").trim();
    } catch (_) { /* sin página del evento: quedan los colores de fábrica */ }
    setTimeout(delLugar, 30000);
  }
  // --- Piezas ----------------------------------------------------------------------------------
  const boton = (texto, alTocar, clase) => {
    const b = el("button", clase || "", texto);
    b.type = "button";
    b.addEventListener("click", alTocar);
    return b;
  };
  const campo = (texto, attrs, tag) => {
    const l = el("label", "", texto), i = el(tag || "input");
    for (const [k, v] of Object.entries(attrs || {})) k === "value" ? (i.value = v) : i.setAttribute(k, v);
    l.append(i);
    l.campo = i;
    return l;
  };
  const tilde = (texto, puesta) => {
    const l = el("label", "tilde"), i = el("input");
    i.type = "checkbox";
    i.checked = !!puesta;
    l.append(i, texto);
    l.campo = i;
    return l;
  };
  /// Una hoja que sube desde abajo. `si`: {texto, hace() → "" o el error}.
  function abrir(titulo, piezas, si) {
    const f = el("form"), error = el("p", "error");
    error.setAttribute("role", "alert");
    const pie = el("div", "fila");
    pie.append(boton(si ? t("Cancelar") : t("Cerrar"), () => { hoja.close(); if (si && si.cancela) si.cancela(); }));
    if (si) {
      const b = el("button", "si", si.texto);
      b.type = "submit";
      pie.append(b);
      f.addEventListener("submit", async (ev) => {
        ev.preventDefault();
        b.disabled = true;
        const e = await si.hace();
        b.disabled = false;
        if (e) error.textContent = e;
        else if (e === "") hoja.close();
      });
    }
    f.append(el("h2", "", titulo), ...piezas, error, pie);
    hoja.replaceChildren(f);
    if (!hoja.open) hoja.showModal();
  }
  hoja.addEventListener("click", (e) => { if (e.target === hoja) hoja.close(); });

  /// «{dia, hora}» del local dentro de `minutos`.
  function dentroDe(minutos) {
    const f = new Date(ahora() + minutos * 60000), op = lugar.huso ? { timeZone: lugar.huso } : {};
    return { dia: f.toLocaleDateString("en-CA", op), hora: f.toLocaleTimeString("en-GB", { ...op, hour: "2-digit", minute: "2-digit" }) };
  }
  const horaDe = (ms) => new Date(ms).toLocaleTimeString("en-GB", { ...(lugar.huso ? { timeZone: lugar.huso } : {}), hour: "2-digit", minute: "2-digit" });
  /// «19:30» si es hoy; si no, con el día.
  function cuando(ms) {
    const op = lugar.huso ? { timeZone: lugar.huso } : {}, dia = (x) => new Date(x).toLocaleDateString("en-CA", op);
    return new Date(ms).toLocaleString(document.documentElement.lang, { ...(dia(ms) === dia(ahora()) ? {} : { weekday: "short", day: "numeric" }), hour: "2-digit", minute: "2-digit", hourCycle: "h23", ...op });
  }

  // --- Precios ----------------------------------------------------------------------------------
  const delProducto = (id) => { for (const l of datos.listas) for (const i of l.items) if (i.id === id) return i; return null; };
  const laDuda = (id) => (datos.privado.dudas || []).find((d) => d.id === id);
  /// Qué quedó: el antes y el después. Si el precio salta demasiado no cambió nada: espera el sí (`dudas`).
  const comoQuedo = (i) => {
    const x = delProducto(i.id);
    if (!x || laDuda(i.id)) return "";
    return x.precio === i.precio ? llenar(t("%1: guardado"), x.nombre) : i.precio ? llenar(t("%1: estaba a %2, ahora está a %3"), x.nombre, i.precio, x.precio) : llenar(t("%1: ahora está a %2"), x.nombre, x.precio);
  };
  function duda(d) {
    const c = el("div", "duda"), f = el("div", "fila");
    c.setAttribute("role", "alert");
    f.append(boton(t("Sí, cambiarlo"), () => tocar("duda_si", { id: d.id }, () => llenar(t("%1: ahora está a %2"), d.nombre, d.ahora))), boton(llenar(t("No, dejar %1"), d.antes), () => tocar("duda_no", { id: d.id })));
    c.append(el("p", "", llenar(d.de === "planilla" ? t("En la planilla, «%1» pasó de %2 a %3. ¿Está bien?") : t("«%1» pasa de %2 a %3. ¿Está bien?"), d.nombre, d.antes, d.ahora)), f);
    return c;
  }
  /// Un precio se escribe con el teclado de números; «2x1» o «consultar», con el otro.
  function campoPrecio(texto, attrs) {
    const c = campo(texto, { inputmode: "decimal", autocomplete: "off", enterkeyhint: "done", ...attrs });
    const b = boton(t("Escribir con letras"), () => { const n = c.campo.inputMode === "decimal"; c.campo.inputMode = n ? "text" : "decimal"; b.textContent = n ? t("Solo números") : t("Escribir con letras"); c.campo.blur(); c.campo.focus(); }, "teclado");
    const caja = el("div");
    caja.append(c, b);
    caja.campo = c.campo;
    return caja;
  }
  function hojaProducto(i) {
    const p = campoPrecio(t("Precio nuevo"), { value: "", placeholder: i.precio || "" });
    p.campo.classList.add("grande");
    const despues = tilde(t("Que cambie más tarde")), m = dentroDe(24 * 60);
    const dia = campo(t("Día"), { type: "date", value: m.dia }), hora = campo(t("Hora"), { type: "time", value: "08:00" });
    const cual = el("div", "fila");
    cual.append(dia, hora);
    cual.hidden = true;
    despues.campo.addEventListener("change", () => { cual.hidden = !despues.campo.checked; });
    const no = C.agotado(i, ahora());
    const piezas = [p, despues, cual];
    if (i.proximo) piezas.unshift(el("p", "", llenar(t("Pasa a %1: %2."), i.proximo.precio, cuando(i.proximo.desdeMs))),
      boton(t("Quitar el precio programado"), async () => { hoja.close(); await tocar("precio_cancelar", { id: i.id }, llenar(t("%1 queda a %2"), i.nombre, i.precio)); }, "mas"));
    const rapido = el("div", "opciones");
    rapido.append(
      boton(no ? t("Ya hay de nuevo") : t("Se terminó por hoy"), async () => { hoja.close(); await tocar("agotado", { id: i.id, agotado: !no }, llenar(no ? t("%1 vuelve a estar") : t("%1 figura agotado por hoy"), i.nombre)); }),
      boton(i.destacado ? t("Dejar de destacar") : t("Destacar"), async () => { hoja.close(); await tocar("item", { id: i.id, destacado: !i.destacado }, i.nombre); }),
      boton(t("Más cambios"), () => hojaEditar(i)));
    piezas.push(rapido);
    abrir(i.nombre + (i.precio ? ", " + i.precio : ""), piezas, {
      texto: t("Cambiar el precio"),
      hace: () => {
        const precio = p.campo.value.trim();
        const args = { id: i.id, precio };
        if (despues.campo.checked) Object.assign(args, { dia: dia.campo.value, hora: hora.campo.value });
        return hacer("precio", args, despues.campo.checked ? llenar(t("%1 cambia de precio: %2"), i.nombre, dia.campo.value + " " + hora.campo.value) : () => comoQuedo(i));
      },
    });
    p.campo.focus();
  }
  function hojaEditar(i, lista) {
    const nombre = campo(t("Nombre"), { value: i ? i.nombre : "", autocomplete: "off" }), detalle = campo(t("Detalle"), { value: i ? i.detalle : "" });
    const precio = campoPrecio(t("Precio"), { value: i ? i.precio : "" }), antes = campo(t("Precio de antes, tachado"), { value: i ? i.precioAntes : "", inputmode: "decimal" });
    const piezas = [nombre, detalle, precio, antes];
    if (i) piezas.push(boton(t("Quitar de la lista"), async () => { hoja.close(); await tocar("quitar", { id: i.id }, llenar(t("Se quitó %1"), i.nombre)); }));
    abrir(i ? i.nombre : t("Producto nuevo"), piezas, {
      texto: t("Guardar"),
      hace: () => {
        const args = { ...(i ? { id: i.id } : { lista: lista.id }), nombre: nombre.campo.value, detalle: detalle.campo.value, precioAntes: antes.campo.value };
        // Sin tocar el precio, uno programado sigue en pie.
        if (!i || precio.campo.value !== i.precio) args.precio = precio.campo.value;
        return hacer("item", args, i ? () => comoQuedo(i) : llenar(t("%1: guardado"), nombre.campo.value));
      },
    });
  }
  function hojaAjustar() {
    const pc = campo(t("¿Cuánto por ciento?"), { type: "number", step: "0.1", inputmode: "decimal", value: "5" });
    pc.campo.classList.add("grande");
    const plata = tilde(t("La misma suma a todos, no un porcentaje")), baja = tilde(t("Es una rebaja"));
    plata.campo.addEventListener("change", () => { pc.firstChild.textContent = plata.campo.checked ? t("¿Cuánto a cada uno?") : t("¿Cuánto por ciento?"); });
    const despues = tilde(t("Que cambien más tarde")), dia = campo(t("Día"), { type: "date", value: dentroDe(24 * 60).dia }), hora = campo(t("Hora"), { type: "time", value: "08:00" }), cual = el("div", "fila");
    cual.append(dia, hora);
    cual.hidden = true;
    despues.campo.addEventListener("change", () => { cual.hidden = !despues.campo.checked; });
    const red = campo(t("Redondear a"), {}, "select");
    for (const [v, x] of [["", t("Como están ahora")], ["0", t("Sin redondear")], ["0.5", (0.5).toLocaleString(document.documentElement.lang || undefined, { minimumFractionDigits: 2 })], ["1", "1"], ["10", "10"], ["50", "50"], ["100", "100"]]) red.campo.append(Object.assign(el("option", "", x), { value: v }));
    const de = campo(t("En"), {}, "select");
    de.campo.append(Object.assign(el("option", "", t("Todas las listas")), { value: "" }));
    for (const l of datos.listas) de.campo.append(Object.assign(el("option", "", l.titulo), { value: l.id }));
    abrir(t("Cambiar todos los precios"), [pc, plata, baja, red, de, despues, cual], {
      texto: t("Ver cómo queda"),
      hace: async () => {
        const n = Math.abs(+pc.campo.value) * (baja.campo.checked ? -1 : 1), args = { probar: true, ...(plata.campo.checked ? { monto: n } : { porcentaje: n }) };
        if (despues.campo.checked) Object.assign(args, { dia: dia.campo.value, hora: hora.campo.value });
        if (red.campo.value !== "") args.redondeo = +red.campo.value;
        if (de.campo.value) args.listas = [de.campo.value];
        const e = await hacer("ajustar", args);
        if (e) return e;
        hojaConfirmar();
        return null; // la hoja sigue abierta, con el antes y después
      },
    });
  }
  function hojaConfirmar() {
    const p = datos.privado.prueba;
    if (!p) return;
    const c = el("div", "cambios");
    for (const x of p.cambios) {
      const r = el("div");
      r.append(el("span", "", x.nombre), el("s", "", x.antes), el("b", "", x.ahora));
      c.append(r);
    }
    const piezas = [el("p", "", llenar(t("Todavía no cambió nada. Cambian %1 precios:"), String(p.cambios.length))), c];
    if (p.pedido.dia) piezas.push(el("p", "", llenar(t("Cambian el %1 a las %2."), new Date(p.pedido.dia + "T12:00").toLocaleDateString(document.documentElement.lang, { weekday: "long", day: "numeric", month: "long" }), p.pedido.hora || "00:00")));
    if (p.sinCambiar.length) piezas.push(el("p", "", llenar(t("Quedan igual: %1."), p.sinCambiar.map((x) => x.nombre).join(", "))));
    // Los que ya tenían un precio para más adelante: con un cambio para ya lo conservan; uno programado lo reemplaza.
    const prog = p.programados || [];
    if (prog.length) piezas.push(el("p", "", llenar(p.pedido.dia ? t("Reemplaza el precio que ya tenían programado: %1.") : t("Conservan el precio que tienen programado: %1."),
      prog.map((x) => x.nombre + " (" + x.precio + ", " + cuando(x.desdeMs) + ")").join(", "))));
    abrir(t("Así quedan"), piezas, { texto: t("Cambiarlos"), hace: () => hacer("ajustar_confirmar", {}, p.pedido.dia ? t("Los precios quedaron programados") : t("Precios cambiados en todas las teles")), cancela: () => tocar("ajustar_cancelar") });
  }
  function precios() {
    const f = (datos.privado.dudas || []).map(duda), pl = datos.privado.planilla;
    if (pl && pl.porTomar) f.push(el("p", "", t("Hay una planilla conectada que todavía no cambió nada. El sí se da en la computadora, en «Precios».")));
    else if (pl && pl.distintos.length) {
      const d = el("details");
      d.append(el("summary", "", llenar(t("Distintos de la planilla: %1"), String(pl.distintos.length))), el("p", "", pl.distintos.slice(0, 20).map((x) => x.nombre + ": " + llenar(t("acá %1, en la planilla %2"), x.aca || "—", x.planilla)).join(". ")));
      f.push(d);
    }
    const h = el("div", "herramientas"), b = el("input");
    b.type = "search";
    b.placeholder = t("Buscar un producto");
    b.setAttribute("aria-label", b.placeholder);
    b.value = busca;
    b.id = "busca";
    b.addEventListener("input", () => { busca = b.value; pintar(); });
    h.append(b, boton(t("Todos %"), hojaAjustar));
    f.push(h);
    if (!busca) f.push(...deshacer());
    if (datos.privado.prueba) f.push(boton(t("Hay un aumento sin confirmar. Verlo"), hojaConfirmar, "mas si"));
    const llano = (s) => s.normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase();
    let hay = 0;
    for (const l of datos.listas) {
      const items = l.items.filter((i) => llano(i.nombre).includes(llano(busca)));
      if (busca && !items.length) continue;
      hay++;
      const s = el("section", "lista"), c = el("header");
      c.append(el("h2", "", l.titulo));
      if (l.horario && l.horario.desde) c.append(el("span", "", llenar(t("%1 a %2"), l.horario.desde, l.horario.hasta)));
      if (l.horario && datos.privado.ahora.includes(l.id)) c.append(el("span", "ahora", t("Ahora")));
      s.append(c);
      for (const i of items) {
        const no = C.agotado(i, ahora()), r = boton("", () => hojaProducto(i), "renglon" + (no ? " no" : i.precio ? "" : " falta"));
        const que = el("div", "que");
        que.append(el("span", "", i.nombre));
        const abajo = i.proximo ? llenar(t("Pasa a %1: %2."), i.proximo.precio, cuando(i.proximo.desdeMs)) : i.detalle;
        if (abajo) que.append(el("small", "", abajo));
        r.append(que, el("span", "cuanto", no ? t("Agotado") : i.precio || t("Sin precio")));
        s.append(r);
      }
      if (!busca) s.append(boton(t("Agregar un producto"), () => hojaEditar(null, l), "mas"));
      f.push(s);
    }
    if (!hay) f.push(el("p", "vacio", busca ? t("Ningún producto se llama así.") : t("Todavía no hay listas. Se cargan una vez en la computadora, pegando la planilla.")));
    return f;
  }

  // --- Turnos --------------------------------------------------------------------------------------
  function turnos() {
    const f = [], tu = datos.turno, ps = datos.puestos;
    if (ps.length && !ps.some((p) => p.id === puesto)) puesto = ps.length === 1 ? ps[0].id : "";
    if (ps.length > 1) {
      const c = el("div", "puestos");
      for (const p of ps) {
        const b = boton(p.nombre, () => { puesto = p.id; guardar("puesto", puesto); pintar(true); });
        b.setAttribute("aria-pressed", String(p.id === puesto));
        c.append(b);
      }
      f.push(el("p", "", t("¿Desde dónde llamás?")), c);
    }
    // Con varios lugares, cada uno ve, repite y deshace el último suyo: el otro consultorio no se toca.
    const elegido = ps.find((p) => p.id === puesto), porPuesto = (tu && tu.porPuesto) || {};
    const suyo = ps.length > 1 ? (elegido && porPuesto[elegido.nombre] ? { numero: porPuesto[elegido.nombre], puesto: elegido.nombre } : null) : tu;
    const n = el("div", "numero-turno");
    n.append(el("b", "", suyo ? suyo.numero : "—"), el("span", "", suyo ? suyo.puesto || t("Turno") : t("Todavía no llamaste a nadie")));
    const sig = boton(t("Llamar al siguiente"), () => tocar("turno_siguiente", puesto ? { puesto } : {}), "siguiente si");
    sig.disabled = ps.length > 1 && !puesto;
    const fila = el("div", "fila");
    const rep = boton(t("Llamar otra vez"), () => tocar("turno_repetir", puesto ? { puesto } : {})), atras = boton(t("Volver uno atrás"), () => tocar("turno_anterior", puesto ? { puesto } : {}));
    rep.disabled = !suyo;
    atras.disabled = !suyo;
    fila.append(rep, atras);
    f.push(n, sig, fila, boton(t("Llamar un número"), () => {
      const x = campo(t("Número"), { placeholder: "A 45", autocomplete: "off", autocapitalize: "characters" });
      x.campo.classList.add("grande");
      // Un número suelto (el que se salteó y volvió) no mueve la cola; para empezar desde otro número, se pide.
      const seguir = tilde(t("Seguir la cola desde este número"), false);
      abrir(t("Llamar un número"), [x, seguir], { texto: t("Llamar"), hace: () => hacer("turno_poner", { numero: x.campo.value, seguir: seguir.campo.checked, ...(puesto ? { puesto } : {}) }, llenar(t("Turno %1"), x.campo.value)) });
      x.campo.focus();
    }, "mas"));
    return f;
  }

  // --- Avisos ----------------------------------------------------------------------------------------
  function hojaAviso(a) {
    const x = campo(t("¿Qué querés avisar?"), { value: a ? a.texto : "", maxlength: "160", enterkeyhint: "done" }, "textarea");
    const hasta = campo(t("Se saca solo"), {}, "select");
    const op = [["60", t("En una hora")], ["180", t("En tres horas")], ["hoy", t("Al terminar el día")], ["", t("Nunca, lo saco yo")]];
    if (a) op.unshift(["igual", t("Como estaba")]);
    for (const [v, s] of op) hasta.campo.append(Object.assign(el("option", "", s), { value: v }));
    hasta.campo.value = a ? "igual" : "hoy";
    const u = tilde(t("Urgente: ocupa toda la pantalla"), a && a.urgente);
    const piezas = [x];
    if (!a) {
      const o = el("div", "opciones");
      for (const s of [t("Volvemos en 10 minutos"), t("Hoy cerramos a las 14"), t("Hoy no hay sistema para pagar con tarjeta")]) o.append(boton(s, () => { x.campo.value = s; }));
      piezas.push(o);
    }
    piezas.push(hasta, u);
    abrir(a ? t("Cambiar el aviso") : t("Aviso nuevo"), piezas, {
      texto: t("Mostrarlo"),
      hace: () => {
        const v = hasta.campo.value, args = { texto: x.campo.value.trim(), urgente: u.campo.checked };
        if (a) args.id = a.id;
        if (v === "hoy") args.finDelDia = true; // el día del local, que termina cuando empieza el siguiente (ajustes)
        else if (v === "") args.hastaDia = args.hastaHora = "";
        else if (v !== "igual") { const m = dentroDe(+v); args.hastaDia = m.dia; args.hastaHora = m.hora; }
        return hacer("aviso", args, t("El aviso ya está en las teles"));
      },
    });
    if (!a) x.campo.focus();
  }
  function avisos() {
    const f = [boton(t("Aviso nuevo"), () => hojaAviso(null), "mas si")];
    const estado = { ahora: t("Se está viendo"), despues: t("Empieza después"), vencido: t("Ya terminó") };
    const s = el("section", "lista");
    for (const a of datos.privado.avisos) {
      const r = boton("", () => hojaAviso(a), "renglon"), que = el("div", "que");
      que.append(el("span", "", a.texto), el("small", "", estado[a.estado] + (a.urgente ? " · " + t("Urgente") : "") + (a.hastaMs && a.estado !== "vencido" ? " · " + llenar(t("hasta: %1"), cuando(a.hastaMs)) : "")));
      const fila = el("div", "fila-aviso fila");
      r.append(que);
      fila.append(r);
      const x = boton(t("Sacar"), () => tocar("quitar", { id: a.id }, t("Aviso sacado")));
      x.classList.add("chico");
      fila.append(x);
      s.append(fila);
    }
    f.push(...deshacer());
    f.push(datos.privado.avisos.length ? s : el("p", "vacio", t("No hay avisos. Uno nuevo aparece en todas las teles en dos segundos.")));
    return f;
  }

  // --- Teles --------------------------------------------------------------------------------------------
  const MUESTRA = () => ({ listas: t("Las listas de precios"), turnos: t("Los turnos"), avisos: t("Solo los avisos"), vivo: t("Un video o un partido") });
  function hojaTele(p) {
    const que = campo(t("Qué se ve"), {}, "select"), v = campo(t("Enlace de YouTube"), { type: "url", inputmode: "url", value: p.vivo || "", placeholder: "https://…" });
    for (const [k, x] of Object.entries(MUESTRA())) que.campo.append(Object.assign(el("option", "", x), { value: k }));
    que.campo.value = p.muestra;
    const elegidas = el("div"), tildes = datos.listas.map((l) => { const x = tilde(l.titulo, !p.listas.length || p.listas.includes(l.id)); x.lista = l.id; return x; });
    elegidas.append(...tildes);
    const hasta = campo(t("¿Hasta qué hora? Después vuelven los precios"), { type: "time", value: p.vivoHastaMs > ahora() ? horaDe(p.vivoHastaMs) : "" });
    const letra = campo(t("Letra"), {}, "select");
    for (const [k, x] of [["grande", t("Grande")], ["mediana", t("Mediana: entran más")], ["columnas", t("Dos columnas: entran el doble")]]) letra.campo.append(Object.assign(el("option", "", x), { value: k }));
    letra.campo.value = p.letra || "grande";
    const ver = () => { v.hidden = hasta.hidden = que.campo.value !== "vivo"; elegidas.hidden = letra.hidden = que.campo.value !== "listas"; };
    que.campo.addEventListener("change", ver);
    ver();
    const piezas = [que, elegidas, letra, v, hasta];
    if (p.muestra === "turnos" || p.turno) piezas.push(boton(t("Probar el sonido"), () => tocar("sonido_probar", { id: p.id }, t("Tiene que sonar ahora en esa tele")), "mas"));
    abrir(p.nombre, piezas, {
      texto: t("Cambiar esta tele"),
      hace: () => {
        const ids = tildes.filter((x) => x.campo.checked).map((x) => x.lista), args = { id: p.id, muestra: que.campo.value };
        if (args.muestra === "listas") {
          if (tildes.length && !ids.length) return t("Elegí al menos una lista.");
          args.listas = ids.length === tildes.length ? [] : ids;
          args.letra = letra.campo.value;
        }
        if (args.muestra === "vivo") {
          if (!C.vivo(v.campo.value)) return t("Ese enlace no se puede mostrar. Sirve el de un video o un vivo de YouTube.");
          args.vivo = v.campo.value.trim();
          // Una hora que hoy ya pasó es la de mañana: el partido termina de madrugada.
          const h = hasta.campo.value;
          Object.assign(args, { vivoDesdeDia: "", vivoDesdeHora: "", vivoHastaHora: h, vivoHastaDia: h ? dentroDe(h > dentroDe(0).hora ? 0 : 24 * 60).dia : "" });
        }
        return hacer("pantalla", args, llenar(t("%1: cambiada"), p.nombre));
      },
    });
  }
  // Quién contesta lo lleva el programa y queda guardado: es lo mismo que se ve en la ventana.
  const laTele = (p) => (datos.privado.teles || {})[p.id] || { estado: "falta", desde: [] };
  const como = (p) => {
    const e = laTele(p);
    if (e.estado === "falta") return t("Falta ponerla");
    if (e.estado === "caida") return llenar(t("No contesta. Última vez: %1"), cuando(e.vistaMs));
    if (e.sonido === "sin sonido") return t("No suena: tocá OK en el control de la tele");
    if (e.sonido === "sin voz") return t("Suena, pero no sabe hablar");
    return e.copias > 1 ? llenar(t("Abierta en %1 aparatos"), String(e.copias)) : e.estado === "espera" ? t("Volviendo…") : t("Anda");
  };
  const mal = (p) => laTele(p).estado === "caida";
  function lasTeles() {
    if (!datos.pantallas.length) return [el("p", "vacio", t("Todavía no hay teles. Se agregan una vez en la computadora."))];
    const s = el("section", "lista");
    for (const p of datos.pantallas) {
      const largo = como(p) !== t("Anda"), r = boton("", () => hojaTele(p), "renglon" + (mal(p) || laTele(p).sonido === "sin sonido" ? " falta" : "")), que = el("div", "que");
      que.append(el("span", "", p.nombre), el("small", "", MUESTRA()[p.muestra]));
      if (largo) que.append(el("strong", "cuanto", como(p)));
      r.append(que);
      if (!largo) r.append(el("span", "cuanto", como(p)));
      s.append(r);
    }
    const f = [s];
    if (datos.pantallas.some(mal))
      f.push(el("p", "", t("Si una no contesta: fijate que esté prendida, que tenga la red del local y que esté abierta su página. Mientras tanto, sigue mostrando lo último que recibió.")));
    f.push(...deshacer());
    return f;
  }

  // --- Los otros locales (plugin «mis-locales») ------------------------------------------------------------
  function malEn(l) {
    if (!l.contesta) return l.vistoMs ? llenar(t("No contesta. Última vez: %1"), cuando(l.vistoMs)) : t("No contesta");
    const x = l.local || {}, no = (x.teles || []).filter((p) => p.estado === "caida").map((p) => p.nombre);
    return [no.length ? llenar(t("No contesta: %1"), no.join(", ")) : "", x.planilla && x.planilla.estado !== "bien" ? t("No lee la planilla") : "",
      x.planilla && x.planilla.distintos ? llenar(t("Distintos de la planilla: %1"), String(x.planilla.distintos)) : "", x.dudas ? llenar(t("Precios que esperan un sí: %1"), String(x.dudas)) : ""].filter(Boolean).join(". ");
  }
  function losLocales() {
    const s = el("section", "lista");
    for (const l of [...datos.privado.locales].sort((a, b) => (malEn(b) ? 1 : 0) - (malEn(a) ? 1 : 0))) {
      const m = malEn(l), r = el("div", "renglon" + (m ? " falta" : "")), que = el("div", "que"), teles = ((l.local || {}).teles || []);
      que.append(el("span", "", l.nombre), el("small", "", llenar(t("Teles: %1"), String(teles.length))));
      if (m) que.append(el("strong", "cuanto", m));
      r.append(que);
      if (!m) r.append(el("span", "cuanto", t("Todo bien")));
      s.append(r);
    }
    return [s];
  }

  // --- Dibujar -------------------------------------------------------------------------------------------
  const SOLAPAS = [["precios", () => t("Precios"), precios], ["turnos", () => t("Turnos"), turnos], ["avisos", () => t("Avisos"), avisos], ["teles", () => t("Teles"), lasTeles], ["locales", () => t("Locales"), losLocales]];
  const hayLocales = () => (datos.privado.locales || []).length > 0;
  function pintar(forzado) {
    if (!datos || !datos.privado) return;
    // Solo lo que andaba y dejó de andar: una tele que falta poner no es una alarma.
    const caidas = datos.pantallas.filter(mal).map((p) => p.nombre), pl = datos.privado.planilla;
    const dice = [caidas.length ? llenar(t("No contesta: %1"), caidas.join(", ")) : "", pl && pl.avisar ? llenar(t("%1: no se puede leer la planilla de precios desde: %2"), $("lugar").textContent, cuando(pl.desdeMs)) : ""].filter(Boolean).join(". ");
    $("alerta").hidden = !dice || !lugar.listo; // con el nombre y la hora del local
    if ($("alerta").textContent !== dice) $("alerta").textContent = dice;
    if (solapa === "locales" && !hayLocales()) solapa = "precios";
    // Solo si cambió algo: rehacer la página en cada pregunta le saca el dedo a quien está tocando.
    const f = JSON.stringify([solapa, busca, puesto, datos, Math.floor(ahora() / 60000)]);
    if (f === firma && forzado !== true) return;
    firma = f;
    const escribia = document.activeElement && document.activeElement.id === "busca";
    const donde = escribia ? document.activeElement.selectionStart : 0;
    const [, , arma] = SOLAPAS.find((s) => s[0] === solapa) || SOLAPAS[0];
    vista.replaceChildren(...arma());
    if (escribia && $("busca")) { $("busca").focus(); $("busca").setSelectionRange(donde, donde); }
    $("solapas").replaceChildren(...SOLAPAS.filter((x) => x[0] !== "locales" || hayLocales()).map(([id, nombre]) => {
      const b = boton(nombre(), () => { solapa = id; guardar("solapa", id); pintar(true); scrollTo(0, 0); });
      if (id === solapa) b.setAttribute("aria-current", "page");
      return b;
    }));
  }

  let empezo = false;
  BA.conexion.arrancar({
    alListo() {
      if (!BA.control.puede("oficio")) {
        BA.conexion.mensaje(t("Este teléfono no puede cambiar la cartelera"), t("En la computadora, en «Puesta en marcha», tocá «Emparejar un teléfono», escaneá el código y aprobalo."), false);
        return;
      }
      if (empezo) return; // volvió la conexión: las preguntas siguen solas
      empezo = true;
      delLugar();
      preguntar();
    },
  });
})();
