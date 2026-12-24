// La puerta (index.html): pregunta la lista al programa y marca en ella. No guarda nada: con dos
// personas recibiendo, manda lo que dice el programa.
(() => {
  "use strict";
  const PREGUNTA_MS = 2000, TOPE = 60;
  const hoja = $("hoja"), buscador = $("busca");
  const llenar = (s, ...v) => BAi18n.llenar(s, ...v);
  const llano = (s) => String(s || "").trim().normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase();
  const numero = (x) => Number(x || 0).toLocaleString(document.documentElement.lang || undefined, { maximumFractionDigits: 2 });

  // `codigo`: el de quien se acaba de recibir. El programa manda ese y ningún otro.
  let datos = null, filtro = "todos", llegado = "", codigo = "", firma = "";
  const todos = () => (datos && datos.privado && datos.privado.miembros) || [];
  const de = (id) => todos().find((m) => m.id === id) || null;
  const persona = (m) => m.titular || m.id;
  const nombre = (m) => (m.unidad ? m.unidad + " · " : "") + m.nombre;
  /// Las boletas de quien llegó: la suya, sus otras unidades y las que representa.
  const votaPor = (id) => todos().filter((m) => m.cuenta && m.puedeVotar && (persona(m) === id || (!m.presente && m.apoderado === id)
    || (m.titular && !m.presente && (de(m.titular) || {}).apoderado === id)));

  // --- Hablar con el programa ----------------------------------------------------------------------
  const poner = (r) => { datos = r && r.vista ? r.vista : r; pintar(); };
  async function preguntar() {
    if (document.visibilityState === "visible") {
      try { poner(await BA.control.llamar("oficio", { accion: "ver" })); } catch (_) { /* la conexión ya lo dice arriba */ }
    }
    setTimeout(preguntar, PREGUNTA_MS);
  }
  /// Hace algo en la lista. Devuelve "" o el error.
  async function hacer(accion, args) {
    try {
      const r = await BA.control.llamar("oficio", { accion, datos: args || {} });
      if (r && r.error) return r.error;
      if (navigator.vibrate) navigator.vibrate(20);
      if (accion === "llego") codigo = (((r && r.vista && r.vista.privado || {}).miembros || []).find((m) => m.id === args.id) || {}).codigo || "";
      poner(r && r.vista ? r : await BA.control.llamar("oficio", { accion: "ver" }));
      if (((datos || {}).privado || {}).pedido) BA.control.avisar(t("Quedó pedido: lo confirma alguien en la computadora."));
      return "";
    } catch (e) { return e.message; }
  }
  const tocar = async (accion, args) => { const e = await hacer(accion, args); if (e) BA.control.avisar(e, true); return !e; };
  async function llego(m, como) {
    if (!(await tocar("llego", { id: m.id, como: como || "sala" }))) return;
    llegado = persona(m);
    buscador.value = "";
    if (hoja.open) hoja.close();
    pintar(true);
    scrollTo(0, 0);
  }

  // --- Piezas ----------------------------------------------------------------------------------------
  const boton = (texto, alTocar, clase) => {
    const b = el("button", clase || "", texto);
    b.type = "button";
    b.addEventListener("click", alTocar);
    return b;
  };
  const campo = (texto, attrs) => {
    const l = el("label", "", texto), i = el("input");
    for (const [k, v] of Object.entries(attrs || {})) i.setAttribute(k, v);
    l.append(i);
    l.campo = i;
    return l;
  };
  function abrir(titulo, ...piezas) {
    hoja.replaceChildren(el("h2", "", titulo), ...piezas, boton(t("Cerrar"), () => hoja.close(), "cerrar"));
    if (!hoja.open) hoja.showModal();
  }
  hoja.addEventListener("click", (e) => { if (e.target === hoja) hoja.close(); });
  const enHoja = (accion, args) => async () => { if (await tocar(accion, args)) hoja.close(); };

  // --- Lo que no es solo llegar -------------------------------------------------------------------------
  function hojaPoder(m) {
    const b = campo(t("¿Quién lo representa?"), { type: "search", autocomplete: "off", placeholder: t("Apellido o unidad") });
    const l = el("div", "lista");
    const ver = () => {
      const q = llano(b.campo.value).split(/\s+/);
      l.replaceChildren(...todos().filter((x) => x.id !== m.id && !x.titular && !x.apoderado && q.every((p) => x.buscar.includes(p))).slice(0, 8)
        .map((x) => boton(nombre(x), enHoja("poder", { id: m.id, a: x.id }), "elegir")));
    };
    b.campo.addEventListener("input", ver);
    ver();
    abrir(llenar(t("%1 da su poder"), m.nombre), b, l, el("p", "tenue", t("Quedate con el papel firmado: va con el acta.")));
    b.campo.focus();
  }
  function hojaDe(m) {
    const p = [el("p", "", como(m) || t("Todavía no llegó"))];
    if (!m.presente) {
      p.push(boton(t("Llegó"), () => llego(m), "si"), boton(t("Está a distancia"), () => llego(m, "remoto")));
      p.push(m.apoderado ? boton(t("Quitar el poder"), enHoja("poder", { id: m.id, a: "" })) : boton(t("Dar su poder a…"), () => hojaPoder(m)));
    } else {
      p.push(boton(t("Se fue"), () => abrir(llenar(t("¿%1 se fue?"), m.nombre), el("p", "tenue", t("Deja de contar para el quórum.")), boton(t("Sí, se fue"), enHoja("se_fue", { id: m.id }), "si"))), boton(t("No llegó: lo marqué por error"), enHoja("se_fue", { id: m.id, error: true })));
    }
    p.push(boton(m.debe ? t("Marcar que pagó") : t("Marcar que debe"), enHoja("corregir", { id: m.id, debe: !m.debe })));
    if (m.titular) p.push(boton(t("Es otra persona con el mismo nombre"), enHoja("misma_persona", { id: m.id, de: "" })));
    abrir(nombre(m), ...p);
  }
  function hojaNueva() {
    const n = campo(t("Nombre y apellido"), { autocomplete: "off" }), u = campo(t("Unidad"), { autocomplete: "off" });
    n.campo.value = buscador.value;
    const alta = (args) => async () => {
      if (!(await tocar("agregar", args()))) return;
      buscador.value = n.campo.value;
      hoja.close();
      pintar(true);
    };
    abrir(t("No está en la lista"), el("p", "tenue", t("Preguntá primero en la mesa: quien se suma acá cuenta para el quórum.")), n, u,
      boton(t("Es miembro"), alta(() => ({ nombre: n.campo.value, unidad: u.campo.value })), "si"),
      boton(t("Solo trae poderes"), alta(() => ({ nombre: n.campo.value, invitado: true }))));
    n.campo.focus();
  }

  // --- Dibujar --------------------------------------------------------------------------------------------
  function como(m) {
    const r = [];
    if (m.dice) r.push(t("dice que llegó"));
    if (m.corteMin >= 0) r.push(t("se le cortó la conexión"));
    if (m.presente) r.push(llenar(m.como === "remoto" ? t("a distancia desde las %1") : t("llegó a las %1"), m.llego));
    else if (m.apoderado) r.push(llenar(m.apoderadoEsta ? t("lo representa %1") : t("dio poder a %1, que no llegó"), m.apoderadoNombre));
    if (m.representa > 0) r.push(llenar(t("representa a %1"), String(m.representa)));
    if (m.titular) r.push(llenar(t("es la misma persona de %1"), (de(m.titular) || {}).unidad || ""));
    if (m.invitado) r.push(t("solo trae poderes"));
    if (m.debe) r.push(m.puedeVotar ? t("debe") : t("debe, no vota"));
    return r.join(" · ");
  }
  const FILTROS = [["todos", () => t("Todos"), () => true], ["faltan", () => t("Faltan"), (m) => !m.presente && !m.cuenta],
    ["estan", () => t("Están"), (m) => m.presente], ["poder", () => t("Con poder"), (m) => m.apoderado || m.representa > 0]];
  function renglon(m) {
    const r = el("div", "renglon" + (m.presente ? " esta" : ""));
    const b = boton("", () => hojaDe(m), "quien"), que = el("span", "que");
    que.append(el("b", "", m.nombre));
    if (como(m)) que.append(el("small", "", como(m)));
    b.append(el("span", "unidad", m.unidad), que);
    r.append(b, m.presente ? el("span", "ya", "✓") : boton(t("Llegó"), () => llego(m), "si llego"));
    if (m.presente) r.lastElementChild.setAttribute("aria-label", t("Está"));
    return r;
  }
  function recien() {
    const m = de(llegado), c = $("llegado");
    c.hidden = !m || !m.presente;
    if (c.hidden) return;
    const s = votaPor(m.id);
    const dice = s.length === 0 ? t("No vota.") : s.length === 1 && s[0].id === m.id ? t("Vota con este código en su teléfono.")
      : llenar(t("Tiene %1 votos: %2."), String(s.length), s.map((x) => x.unidad || x.nombre).join(", "));
    const fila = el("div", "fila");
    fila.append(boton(t("No era esta persona"), async () => { if (await tocar("se_fue", { id: m.id, error: true })) { llegado = ""; pintar(true); } }),
      boton(t("Listo"), () => { llegado = ""; pintar(true); buscador.focus(); }, "si"));
    c.replaceChildren(el("p", "nombre", m.nombre), codigo || !s.length ? el("p", "codigo", s.length ? codigo : "") : el("p", "", t("Su código ya se mostró una vez. Pedilo en la computadora.")), el("p", "", dice), fila);
  }
  function pintar(forzado) {
    if (!datos || !datos.privado) return;
    // Solo si cambió algo: rehacer la lista en cada pregunta le saca el dedo a quien está tocando.
    const f = JSON.stringify([datos, filtro, llegado, buscador.value]);
    if (f === firma && forzado !== true) return;
    firma = f;
    const estan = (datos.presentes || 0) + (datos.representados || 0);
    $("quorum").replaceChildren(el("b", "", String(estan)), " " + llenar(datos.porUnidad ? t("de %1 unidades") : t("de %1 miembros"), String(datos.total || 0)),
      el("span", "", datos.hayQuorum ? t("Hay quórum") : llenar(datos.masUno ? t("Hace falta más del %1 %.") : t("Hace falta el %1 %."), numero(datos.necesario))));
    $("ancho").style.setProperty("--ancho", Math.min(100, datos.porcentaje || 0) + "%");
    $("falta").style.setProperty("--marca", Math.min(100, datos.necesario || 0) + "%");
    $("filtros").replaceChildren(...FILTROS.map(([id, n, si]) => {
      const b = boton(n() + " " + todos().filter(si).length, () => { filtro = id; pintar(true); });
      b.setAttribute("aria-pressed", String(id === filtro));
      return b;
    }));
    recien();
    const q = llano(buscador.value).split(/\s+/), si = FILTROS.find((x) => x[0] === filtro)[2];
    const l = todos().filter((m) => si(m) && q.every((p) => m.buscar.includes(p)));
    const piezas = l.slice(0, TOPE).map(renglon);
    if (l.length > TOPE) piezas.push(el("p", "tenue", llenar(t("Hay %1 más. Escribí el apellido o la unidad."), String(l.length - TOPE))));
    if (!todos().length) piezas.push(el("p", "vacio", t("Todavía no hay lista. Se pega una vez en la computadora.")));
    else {
      if (!l.length) piezas.push(el("p", "vacio", t("Nadie con eso. Probá con el apellido o la unidad.")));
      piezas.push(boton(t("No está en la lista"), hojaNueva, "alta"));
    }
    $("lista").replaceChildren(...piezas);
  }
  buscador.addEventListener("input", () => pintar());

  /// El tema de la asamblea, el mismo de la página.
  async function delTema() {
    try {
      const e = await (await fetch("/api/v1/evento", { cache: "no-store" })).json();
      if (e.tema) document.documentElement.dataset.tema = e.tema;
    } catch (_) { /* quedan los colores de fábrica */ }
    setTimeout(delTema, 30000);
  }

  let empezo = false;
  BA.conexion.arrancar({
    alListo() {
      if (!BA.control.puede("oficio")) {
        BA.conexion.mensaje(t("Este teléfono no puede marcar en la puerta"), t("En la computadora, abrí «La puerta» y volvé a sumarlo."), false);
        return;
      }
      if (empezo) return; // volvió la conexión: las preguntas siguen solas
      empezo = true;
      delTema();
      preguntar();
    },
  });
})();
