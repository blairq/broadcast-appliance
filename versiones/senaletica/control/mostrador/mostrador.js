// El mostrador (index.html): pregunta la cartelera al programa y la cambia. No guarda nada: si dos
// personas tocan a la vez, manda lo que dice el programa.
(() => {
  "use strict";
  const C = window.Cartelera;
  const PREGUNTA_MS = 2000, TELES_MS = 10000, DESHACER_MS = 8000;
  const vista = $("vista"), hoja = $("hoja");
  const llenar = (s, ...v) => BAi18n.llenar(s, ...v);
  const guardado = (k) => { try { return localStorage.getItem("mostrador-" + k) || ""; } catch (_) { return ""; } };
  const guardar = (k, v) => { try { localStorage.setItem("mostrador-" + k, v); } catch (_) { /* privado */ } };

  let datos = null;                  // la vista de la cartelera, con lo privado
  let lugar = { huso: "", ahora: 0 }; // lo del evento: el huso y la diferencia con el reloj del local
  let vivas = null;                  // las teles que contestan, por nombre (null = no se sabe)
  const vistas = {};                 // cuándo contestó cada una por última vez desde que está abierto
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
    try {
      const r = await BA.control.llamar("oficio", { accion, datos: args || {} });
      if (r && r.error) return r.error;
      if (hecho) avisar(hecho);
      if (navigator.vibrate) navigator.vibrate(20);
      poner(await BA.control.llamar("oficio", { accion: "ver" }));
      return "";
    } catch (e) { return e.message; }
  }
  /// Lo mismo, para un botón suelto: el error va al aviso.
  const tocar = async (accion, args, hecho) => { const e = await hacer(accion, args, hecho); if (e) BA.control.avisar(e, true); };

  let reloj = 0;
  function avisar(texto) {
    const h = $("hecho");
    h.firstElementChild.textContent = texto;
    h.hidden = false;
    clearTimeout(reloj);
    reloj = setTimeout(() => { h.hidden = true; }, DESHACER_MS);
  }
  $("hecho").lastElementChild.addEventListener("click", () => {
    $("hecho").hidden = true;
    tocar("deshacer").then(() => BA.control.avisar(t("Quedó como estaba")));
  });

  async function delLugar() {
    try {
      const e = await (await fetch("/api/v1/evento", { cache: "no-store" })).json();
      lugar = { huso: e.huso || "", ahora: e.ahoraMs ? e.ahoraMs - Date.now() : 0 };
      if (e.nombre) $("lugar").textContent = e.nombre;
      if (e.tema) document.body.dataset.local = e.tema;
      const m = document.querySelector('meta[name="theme-color"]') || document.head.appendChild(Object.assign(document.createElement("meta"), { name: "theme-color" }));
      m.content = getComputedStyle(document.body).getPropertyValue("--principal").trim();
    } catch (_) { /* sin página del evento: quedan los colores de fábrica */ }
    setTimeout(delLugar, 30000);
  }
  async function teles() {
    if (BA.control.puede("superficie_listar") && document.visibilityState === "visible") {
      try {
        const r = await BA.control.llamar("superficie_listar", {});
        vivas = {};
        for (const s of r.superficies || []) { vivas[s.que] = true; vistas[s.que] = ahora(); }
      } catch (_) { vivas = null; }
      pintar();
    }
    setTimeout(teles, TELES_MS);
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
  /// «19:30» si es hoy; si no, con el día.
  function cuando(ms) {
    const op = lugar.huso ? { timeZone: lugar.huso } : {}, dia = (x) => new Date(x).toLocaleDateString("en-CA", op);
    return new Date(ms).toLocaleString(document.documentElement.lang, { ...(dia(ms) === dia(ahora()) ? {} : { weekday: "short", day: "numeric" }), hour: "2-digit", minute: "2-digit", hourCycle: "h23", ...op });
  }

  // --- Precios ----------------------------------------------------------------------------------
  function hojaProducto(i) {
    const p = campo(t("Precio nuevo"), { value: "", placeholder: i.precio || "", inputmode: "decimal", enterkeyhint: "done", autocomplete: "off" });
    p.campo.classList.add("grande");
    const despues = tilde(t("Que cambie más tarde")), m = dentroDe(24 * 60);
    const dia = campo(t("Día"), { type: "date", value: m.dia }), hora = campo(t("Hora"), { type: "time", value: "08:00" });
    const cual = el("div", "fila");
    cual.append(dia, hora);
    cual.hidden = true;
    despues.campo.addEventListener("change", () => { cual.hidden = !despues.campo.checked; });
    const no = C.agotado(i, ahora());
    const piezas = [p, despues, cual];
    if (i.proximo) piezas.unshift(el("p", "", llenar(t("Pasa a %1: %2."), i.proximo.precio, cuando(i.proximo.desdeMs))));
    const rapido = el("div", "opciones");
    rapido.append(
      boton(no ? t("Ya hay de nuevo") : t("Se terminó por hoy"), async () => { hoja.close(); await tocar("agotado", { id: i.id, agotado: !no }, llenar(no ? t("%1 vuelve a estar") : t("%1 figura agotado hasta mañana"), i.nombre)); }),
      boton(i.destacado ? t("Dejar de destacar") : t("Destacar"), async () => { hoja.close(); await tocar("item", { id: i.id, destacado: !i.destacado }, i.nombre); }),
      boton(t("Más cambios"), () => hojaEditar(i)));
    piezas.push(rapido);
    abrir(i.nombre + (i.precio ? " · " + i.precio : ""), piezas, {
      texto: t("Cambiar el precio"),
      hace: () => {
        const precio = p.campo.value.trim();
        const args = { id: i.id, precio };
        if (despues.campo.checked) Object.assign(args, { dia: dia.campo.value, hora: hora.campo.value });
        return hacer("precio", args, despues.campo.checked ? llenar(t("%1 cambia de precio: %2"), i.nombre, dia.campo.value + " " + hora.campo.value) : llenar(t("%1: precio cambiado en todas las teles"), i.nombre));
      },
    });
    p.campo.focus();
  }
  function hojaEditar(i, lista) {
    const nombre = campo(t("Nombre"), { value: i ? i.nombre : "", autocomplete: "off" }), detalle = campo(t("Detalle"), { value: i ? i.detalle : "" });
    const precio = campo(t("Precio"), { value: i ? i.precio : "", inputmode: "decimal" }), antes = campo(t("Precio de antes, tachado"), { value: i ? i.precioAntes : "", inputmode: "decimal" });
    const piezas = [nombre, detalle, precio, antes];
    if (i) piezas.push(boton(t("Quitar de la lista"), async () => { hoja.close(); await tocar("quitar", { id: i.id }, llenar(t("Se quitó %1"), i.nombre)); }));
    abrir(i ? i.nombre : t("Producto nuevo"), piezas, {
      texto: t("Guardar"),
      hace: () => {
        const args = { ...(i ? { id: i.id } : { lista: lista.id }), nombre: nombre.campo.value, detalle: detalle.campo.value, precioAntes: antes.campo.value };
        // Sin tocar el precio, uno programado sigue en pie.
        if (!i || precio.campo.value !== i.precio) args.precio = precio.campo.value;
        return hacer("item", args, llenar(t("%1: guardado"), nombre.campo.value));
      },
    });
  }
  function hojaAjustar() {
    const pc = campo(t("¿Cuánto por ciento?"), { type: "number", step: "0.1", inputmode: "decimal", value: "5" });
    pc.campo.classList.add("grande");
    const baja = tilde(t("Es una rebaja"));
    const red = campo(t("Redondear a"), {}, "select");
    for (const [v, x] of [["", t("Como están ahora")], ["0", t("Sin redondear")], ["0.5", (0.5).toLocaleString(document.documentElement.lang || undefined, { minimumFractionDigits: 2 })], ["1", "1"], ["10", "10"], ["50", "50"], ["100", "100"]]) red.campo.append(Object.assign(el("option", "", x), { value: v }));
    const de = campo(t("En"), {}, "select");
    de.campo.append(Object.assign(el("option", "", t("Todas las listas")), { value: "" }));
    for (const l of datos.listas) de.campo.append(Object.assign(el("option", "", l.titulo), { value: l.id }));
    abrir(t("Cambiar todos los precios"), [pc, baja, red, de], {
      texto: t("Ver cómo queda"),
      hace: async () => {
        const args = { porcentaje: Math.abs(+pc.campo.value) * (baja.campo.checked ? -1 : 1), probar: true };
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
    if (p.sinCambiar.length) piezas.push(el("p", "", llenar(t("Quedan igual: %1."), p.sinCambiar.map((x) => x.nombre).join(", "))));
    abrir(t("Así quedan"), piezas, { texto: t("Cambiarlos"), hace: () => hacer("ajustar_confirmar", {}, t("Precios cambiados en todas las teles")), cancela: () => tocar("ajustar_cancelar") });
  }
  function precios() {
    const f = [];
    const h = el("div", "herramientas"), b = el("input");
    b.type = "search";
    b.placeholder = t("Buscar un producto");
    b.setAttribute("aria-label", b.placeholder);
    b.value = busca;
    b.id = "busca";
    b.addEventListener("input", () => { busca = b.value; pintar(); });
    h.append(b, boton(t("Todos %"), hojaAjustar));
    f.push(h);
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
    const n = el("div", "numero-turno");
    n.append(el("b", "", tu ? tu.numero : "—"), el("span", "", tu ? tu.puesto || t("Turno") : t("Todavía no llamaste a nadie")));
    const sig = boton(t("Llamar al siguiente"), () => tocar("turno_siguiente", puesto ? { puesto } : {}), "siguiente si");
    sig.disabled = ps.length > 1 && !puesto;
    const fila = el("div", "fila");
    const rep = boton(t("Llamar otra vez"), () => tocar("turno_repetir")), atras = boton(t("Volver uno atrás"), () => tocar("turno_anterior"));
    rep.disabled = !tu;
    atras.disabled = !tu;
    fila.append(rep, atras);
    f.push(n, sig, fila, boton(t("Llamar un número"), () => {
      const x = campo(t("Número"), { placeholder: "A 45", autocomplete: "off", autocapitalize: "characters" });
      x.campo.classList.add("grande");
      abrir(t("Llamar un número"), [x], { texto: t("Llamar"), hace: () => hacer("turno_poner", { numero: x.campo.value, ...(puesto ? { puesto } : {}) }, llenar(t("Turno %1"), x.campo.value)) });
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
        if (v === "hoy") args.hastaDia = dentroDe(0).dia;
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
    f.push(datos.privado.avisos.length ? s : el("p", "vacio", t("No hay avisos. Uno nuevo aparece en todas las teles en dos segundos.")));
    return f;
  }

  // --- Teles --------------------------------------------------------------------------------------------
  const MUESTRA = () => ({ listas: t("Las listas de precios"), turnos: t("Los turnos"), avisos: t("Solo los avisos"), vivo: t("Un video en vivo") });
  function hojaTele(p) {
    const que = campo(t("Qué se ve"), {}, "select"), v = campo(t("Enlace de YouTube"), { type: "url", inputmode: "url", value: p.vivo || "", placeholder: "https://…" });
    for (const [k, x] of Object.entries(MUESTRA())) que.campo.append(Object.assign(el("option", "", x), { value: k }));
    que.campo.value = p.muestra;
    const elegidas = el("div"), tildes = datos.listas.map((l) => { const x = tilde(l.titulo, !p.listas.length || p.listas.includes(l.id)); x.lista = l.id; return x; });
    elegidas.append(...tildes);
    const ver = () => { v.hidden = que.campo.value !== "vivo"; elegidas.hidden = que.campo.value !== "listas"; };
    que.campo.addEventListener("change", ver);
    ver();
    abrir(p.nombre, [que, elegidas, v], {
      texto: t("Cambiar esta tele"),
      hace: () => {
        const ids = tildes.filter((x) => x.campo.checked).map((x) => x.lista), args = { id: p.id, muestra: que.campo.value };
        if (args.muestra === "listas") {
          if (tildes.length && !ids.length) return t("Elegí al menos una lista.");
          args.listas = ids.length === tildes.length ? [] : ids;
        }
        if (args.muestra === "vivo") {
          if (!C.vivo(v.campo.value)) return t("Ese enlace no se puede mostrar. Sirve el de un video o un vivo de YouTube.");
          args.vivo = v.campo.value.trim();
        }
        return hacer("pantalla", args, llenar(t("%1: cambiada"), p.nombre));
      },
    });
  }
  const como = (p) => (vivas === null ? "" : vivas[p.nombre] ? t("Anda") : vistas[p.nombre] ? llenar(t("No contesta. Última vez: %1"), cuando(vistas[p.nombre])) : t("No contesta"));
  function lasTeles() {
    if (!datos.pantallas.length) return [el("p", "vacio", t("Todavía no hay teles. Se agregan una vez en la computadora."))];
    const s = el("section", "lista");
    for (const p of datos.pantallas) {
      const no = vivas !== null && !vivas[p.nombre], r = boton("", () => hojaTele(p), "renglon" + (no ? " falta" : "")), que = el("div", "que");
      que.append(el("span", "", p.nombre), el("small", "", MUESTRA()[p.muestra]));
      if (no) que.append(el("strong", "cuanto", como(p)));
      r.append(que);
      if (!no) r.append(el("span", "cuanto", como(p)));
      s.append(r);
    }
    const f = [s];
    if (vivas !== null && datos.pantallas.some((p) => !vivas[p.nombre]))
      f.push(el("p", "", t("Si una no contesta: fijate que esté prendida, que tenga la red del local y que esté abierta su página. Mientras tanto, sigue mostrando lo último que recibió.")));
    return f;
  }

  // --- Dibujar -------------------------------------------------------------------------------------------
  const SOLAPAS = [["precios", () => t("Precios"), precios], ["turnos", () => t("Turnos"), turnos], ["avisos", () => t("Avisos"), avisos], ["teles", () => t("Teles"), lasTeles]];
  function pintar(forzado) {
    if (!datos || !datos.privado) return;
    const caidas = vivas === null ? [] : datos.pantallas.filter((p) => !vivas[p.nombre]).map((p) => p.nombre);
    $("alerta").hidden = !caidas.length;
    $("alerta").textContent = caidas.length ? llenar(t("No contesta: %1"), caidas.join(", ")) : "";
    // Solo si cambió algo: rehacer la página en cada pregunta le saca el dedo a quien está tocando.
    const f = JSON.stringify([solapa, busca, puesto, vivas, datos, Math.floor(ahora() / 60000)]);
    if (f === firma && forzado !== true) return;
    firma = f;
    const escribia = document.activeElement && document.activeElement.id === "busca";
    const donde = escribia ? document.activeElement.selectionStart : 0;
    const [, , arma] = SOLAPAS.find((s) => s[0] === solapa) || SOLAPAS[0];
    vista.replaceChildren(...arma());
    if (escribia && $("busca")) { $("busca").focus(); $("busca").setSelectionRange(donde, donde); }
    $("solapas").replaceChildren(...SOLAPAS.map(([id, nombre]) => {
      const b = boton(nombre(), () => { solapa = id; guardar("solapa", id); pintar(true); scrollTo(0, 0); });
      if (id === solapa) b.setAttribute("aria-current", "page");
      return b;
    }));
  }

  let empezo = false;
  BA.conexion.arrancar({
    alListo() {
      if (!BA.control.puede("oficio")) {
        BA.conexion.mensaje(t("Este teléfono no puede cambiar la cartelera"), t("En la computadora, abrí Control y dale el permiso «oficio»."), false);
        return;
      }
      if (empezo) return; // volvió la conexión: las preguntas siguen solas
      empezo = true;
      delLugar();
      preguntar();
      teles();
    },
  });
})();
