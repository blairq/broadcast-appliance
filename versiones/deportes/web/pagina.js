// La página de OurMatch: el partido que se juega, la llave, las posiciones y los partidos.
// Los datos son los del torneo del programa (e.oficio, tipo «torneo»).
"use strict";
(function () {
  const { h, t, llenar, dia, mayuscula, hoy, guardado, guardar, ficha, alCalendario, repintar, reloj, instante, enElMinuto, compartir } = Oficio;
  const limpio = (s) => String(s || "").replace(/[‹›]/g, "");

  /// Todos los partidos, con dónde van: la ronda o el grupo.
  function todos(d) {
    const l = [];
    // En una liga hay un solo grupo: su nombre no dice nada.
    const grupos = d.grupos || [], unico = grupos.length === 1;
    for (const g of grupos) for (const p of g.partidos || []) l.push(Object.assign({ donde: unico ? "" : g.nombre }, p));
    for (const r of d.rondas || []) {
      for (const p of r.idas || []) l.push(Object.assign({ donde: llenar(t("%1, ida"), limpio(r.nombre)) }, p));
      for (const p of r.partidos || []) l.push(Object.assign({ donde: p.ida ? llenar(t("%1, vuelta"), limpio(r.nombre)) : r.nombre }, p));
    }
    if (d.tercero) l.push(Object.assign({ donde: t("Tercer puesto") }, d.tercero));
    return l;
  }
  const equipoDe = (d, id) => (d.equipos || []).find((x) => x.id === id) || null;
  /// El partido del que sale ese lugar: el que lo define, o la semifinal del que va al tercer puesto.
  function deDonde(d, p, lado) {
    const l = (d.rondas || []).flatMap((r) => r.partidos || []);
    if (d.tercero && p.id === d.tercero.id) return ((d.rondas[d.rondas.length - 2] || {}).partidos || [])[lado === "local" ? 0 : 1] || null;
    return l.find((q) => q.sigue && q.sigue.partido === p.id && q.sigue.lado === lado) || null;
  }
  /// El equipo, o de quiénes sale: «Ganador de Norte o Sur». Quien mira no sabe cuál es «el partido 5».
  function nombreDe(d, p, lado, corto) {
    const e = equipoDe(d, p[lado]);
    if (e) return limpio(e.nombre);
    const q = deDonde(d, p, lado);
    if (!q) return limpio(p[lado + "Texto"]);
    const [a, b] = ["local", "visitante"].map((x) => { const y = equipoDe(d, q[x]); return y && limpio((corto && y.sigla) || y.nombre); });
    const pierde = d.tercero && p.id === d.tercero.id;
    if (a && b) return llenar(pierde ? t("Perdedor de %1 o %2") : t("Ganador de %1 o %2"), a, b);
    return pierde ? t("Perdedor de la semifinal") : t("A definir");
  }
  /// El tiempo como se dice, no como se anota: «2T» es «Segundo tiempo».
  function tiempoDe(p) {
    const c = limpio(p.tiempo).trim(), m = /^([1-5])([TCSE])$/.exec(c);
    if (c === "ET") return t("Entretiempo");
    if (c === "PEN") return t("Penales");
    if (!m) return c || t("En juego");
    const nombres = { T: [t("Primer tiempo"), t("Segundo tiempo")], C: [t("Primer cuarto"), t("Segundo cuarto"), t("Tercer cuarto"), t("Último cuarto")],
      E: [t("Primer tiempo extra"), t("Segundo tiempo extra")],
      S: [t("Primer set"), t("Segundo set"), t("Tercer set"), t("Cuarto set"), t("Quinto set")] };
    const nombre = nombres[m[2]][m[1] - 1] || c;
    return p.minuto && p.estado === "en_juego" ? nombre + " · " + p.minuto + "’" : nombre;
  }
  /// Por sets: los puntos del que se juega y los de los que ya terminaron, desde el local.
  function losSets(p) {
    const van = (p.sets || []).map((s) => (Array.isArray(s) ? s.join("–") : s.local + "–" + s.visitante));
    if (p.estado === "en_juego" && p.puntos) van.push(p.puntos.local + "–" + p.puntos.visitante);
    return van.length ? h("p.penales", llenar(t("Puntos por set: %1"), van.join(", "))) : null;
  }
  const porJugar = (p) => !jugado(p) && !p.libre && !p.motivo;
  /// Lo que falta, en el orden en que se juega (el motor numera los partidos así).
  const queSigue = (l) => l.filter(porJugar).sort((a, b) => ((a.dia || "9") + (a.hora || "99")).localeCompare((b.dia || "9") + (b.hora || "99")) || (a.n || 0) - (b.n || 0));
  const jugado = (p) => p.estado === "final" || p.estado === "en_juego";
  const tantos = (p, lado) => (lado === "local" ? p.tantosLocal : p.tantosVisitante);

  function camiseta(d, id) {
    const eq = equipoDe(d, id);
    return h("i.camiseta", { estilo: { "--equipo": (eq && /^#[0-9a-f]{6}$/i.test(eq.color) && eq.color) || "var(--l)" }, "aria-hidden": "true" });
  }

  // --- El equipo que sigue cada persona: queda en su celular y resalta su camino -----------------
  let seguido = null;
  function seguir(e, d) {
    const eqs = d.equipos || [];
    if (eqs.length < 3) return null;
    if (seguido === null) seguido = guardado(e, "equipo", "");
    const s = h("select", { id: "equipo-seguido", "data-foco": "seguir", al: { change: (ev) => { seguido = ev.target.value; guardar(e, "equipo", seguido); repintar(); } } },
      h("option", { value: "" }, t("Todos los equipos")),
      eqs.map((x) => h("option", { value: x.id, selected: x.id === seguido }, limpio(x.nombre))));
    return h("p.seguir", h("label", { for: "equipo-seguido" }, t("Seguir a")), s);
  }
  const esDelSeguido = (p) => !!seguido && (p.local === seguido || p.visitante === seguido);

  // --- El tablero de arriba --------------------------------------------------------------------
  function lado(d, p, l) {
    return h("div.lado." + l, camiseta(d, p[l]), h("span.lado-nombre", nombreDe(d, p, l)));
  }
  function autores(e, p) {
    const de = (l) => (p.tantos || []).filter((x) => x.lado === l && (x.quien || x.minuto)).map((x, i) => {
      const texto = [limpio(x.quien), x.minuto ? x.minuto + "’" : "", x.tipo === "en_contra" ? t("(en contra)") : x.tipo === "penal" ? t("(de penal)") : ""].filter(Boolean).join(" ");
      const v = enElMinuto(e, x);
      return [i ? ", " : "", v ? h("a", { href: v.url, "aria-label": llenar(t("Ver el tanto: %1"), texto) }, texto) : texto];
    });
    const a = de("local"), b = de("visitante");
    return a.length || b.length ? h("div.autores", h("p", a), h("p", b)) : null;
  }
  function tablero(e, d) {
    const l = todos(d);
    const enJuego = l.find((p) => p.id === d.enJuego) || l.find((p) => p.estado === "en_juego");
    const campeon = equipoDe(d, d.campeon);
    const siguen = queSigue(l).filter((p) => !p.dia || p.dia >= hoy(e));
    if (enJuego) return marcador(e, d, enJuego, h("p.tiempo.en-juego", [tiempoDe(enJuego), enJuego.donde].filter(Boolean).join(" · ")),
      // Con dos canchas, el otro también está a la vista.
      [l.filter((p) => p.estado === "en_juego" && p !== enJuego).map((p) => h("p.despues", llenar(t("También se juega: %1"), linea(d, p)), ", " + [tiempoDe(p), limpio(p.lugar)].filter(Boolean).join(", "))),
        despues(e, d, siguen[0])]);
    if (campeon) return h("div.campeon", h("p", t("Campeón")), h("strong", camiseta(d, campeon.id), limpio(campeon.nombre)),
      h("p.compartir-linea", compartir(e, llenar(t("%1, campeón de %2"), limpio(campeon.nombre), limpio(e.nombre || d.nombre)))));
    // Atrasado también es el que sigue: en una jornada larga el horario se corre. Sin día, solo si
    // ya se está jugando el torneo.
    const enCurso = e.estado === "en_vivo" || e.estado === "pausa";
    const prox = siguen.find((p) => p.dia ? p.dia > hoy(e) || enCurso || (instante(p.dia, p.hora || "23:59", e.huso) || 0) > BAEvento.ahora() - 3600000 : enCurso);
    if (prox) {
      const ms = instante(prox.dia, prox.hora, e.huso);
      return marcador(e, d, prox, h("p.tiempo", [prox.dia === hoy(e) || !prox.dia ? t("El próximo partido") : mayuscula(dia(prox.dia, true)), prox.hora].filter(Boolean).join(", ")),
        ms > BAEvento.ahora() && ms - BAEvento.ahora() < 86400000 ? h("p.falta", t("Falta") + " ", reloj(ms, "0:00")) : null);
    }
    const fin = l.filter((p) => p.estado === "final" && !p.libre);
    if (fin.length) { const u = fin[fin.length - 1]; return marcador(e, d, u, h("p.tiempo", [t("Terminó"), u.donde].filter(Boolean).join(" · "))); }
    return null;
  }
  const linea = (d, p) => nombreDe(d, p, "local") + (jugado(p) ? " " + p.tantosLocal + " – " + p.tantosVisitante + " " : " – ") + nombreDe(d, p, "visitante");
  function despues(e, d, p) {
    return p ? h("p.despues", llenar(t("Después: %1"), linea(d, p)), p.hora && ", " + (p.dia && p.dia !== hoy(e) ? dia(p.dia, true) + " " : "") + p.hora) : null;
  }
  function marcador(e, d, p, arriba, abajo) {
    const va = jugado(p);
    return h("div.marcador", { "aria-live": va ? "polite" : null }, arriba,
      h("div.resultado", lado(d, p, "local"),
        h("p.cuenta", va ? [h("b", String(p.tantosLocal)), h("span", { "aria-hidden": "true" }, "–"), h("b", String(p.tantosVisitante))] : h("span.contra", t("vs."))),
        lado(d, p, "visitante")),
      p.global && h("p.penales", llenar(t("Global: %1 a %2"), p.global.local, p.global.visitante)),
      p.penales && h("p.penales", llenar(t("Penales: %1 a %2"), p.penales.local, p.penales.visitante)), losSets(p), autores(e, p), abajo,
      h("p.compartir-linea", compartir(e, linea(d, p) + (limpio(e.nombre) ? ". " + limpio(e.nombre) : ""))));
  }

  // --- La llave ----------------------------------------------------------------------------------
  // Cada ronda es una columna. El orden de los partidos sale de la final para atrás (quién le da el
  // ganador a quién), así las líneas nunca se cruzan aunque se hayan cargado en otro orden.
  function enOrden(rondas) {
    const por = {};
    for (const r of rondas) for (const p of r.partidos) if (p.sigue) (por[p.sigue.partido] = por[p.sigue.partido] || {})[p.sigue.lado] = p;
    const filas = rondas.map(() => []);
    const n = rondas.length;
    const bajar = (p, i) => {
      if (i < 0) return;
      filas[i].push(p);
      if (i === 0) return;
      const de = (p && por[p.id]) || {};
      bajar(de.local || null, i - 1);
      bajar(de.visitante || null, i - 1);
    };
    for (const p of rondas[n - 1].partidos) bajar(p, n - 1);
    // Lo que no está enganchado a la final (una llave a medio armar) va abajo, no se pierde.
    rondas.forEach((r, i) => { for (const p of r.partidos) if (!filas[i].includes(p)) filas[i].push(p); });
    return filas;
  }
  /// Cómo quiere verla quien organiza (d.arbol lo resuelve el programa; la escena usa lo mismo).
  const arbolDe = (d) => Object.assign({ colores: null, forma: "derecha", desde: 0, tercero: true, escudos: false, horarios: true, resaltados: [] }, d.arbol);
  const idaDe = (d, p) => (p.ida ? (d.rondas || []).flatMap((r) => r.idas || []).find((x) => x.id === p.ida) : null) || null;
  /// En una llave de ida y vuelta: cómo salió cada partido, contado desde el local de la vuelta.
  function idaYVuelta(d, p) {
    const i = idaDe(d, p);
    if (!i || !jugado(i)) return "";
    const ida = i.local === p.local ? i.tantosLocal + "–" + i.tantosVisitante : i.tantosVisitante + "–" + i.tantosLocal;
    return jugado(p) ? llenar(t("Ida %1, vuelta %2"), ida, p.tantosLocal + "–" + p.tantosVisitante) : llenar(t("Ida %1"), ida);
  }
  function cruce(d, p) {
    const a = arbolDe(d), partes = idaYVuelta(d, p), va = !p.libre && (jugado(p) || !!partes);
    const fila = (l) => {
      const gana = p.ganador === l, pierde = p.ganador && !gana && p.ganador !== "empate";
      const escudo = a.escudos && (equipoDe(d, p[l]) || {}).escudo;
      return h("div.cruce-equipo" + (gana ? ".gana" : pierde ? ".pierde" : "") + (p[l] ? "" : ".a-definir") + (p[l] && p[l] === seguido ? ".seguido" : ""),
        escudo ? h("img.escudo", { src: "/evento/" + encodeURIComponent(escudo), alt: "" }) : camiseta(d, p[l]), h("span.cruce-nombre", nombreDe(d, p, l, true)),
        va && h("b.num", String(p.global ? p.global[l] : tantos(p, l)), p.penales && h("small", { "aria-label": llenar(t("%1 en penales"), p.penales[l]) }, "(" + p.penales[l] + ")")),
        gana && h("span.oculto-visual", t("pasa de ronda")));
    };
    const cuando = a.horarios ? [p.dia && mayuscula(dia(p.dia, true)), p.hora] : [];
    return h("article.cruce" + (p.estado === "en_juego" ? ".jugando" : "") + (esDelSeguido(p) ? ".camino" : "") + ((a.resaltados || []).includes(p.id) ? ".resaltado" : ""),
      fila("local"), p.libre ? h("div.cruce-equipo.a-definir", h("span.cruce-nombre", t("Pasa sin jugar"))) : fila("visitante"),
      h("p.cruce-pie", p.estado === "en_juego" ? [h("strong", tiempoDe(p)), partes && ". " + partes]
        : p.motivo && p.estado !== "final" ? h("strong", limpio(p.motivo))
        : p.estado === "final" ? (p.libre ? "" : partes || limpio(p.motivo) || t("Terminó")) : [partes, ...cuando, limpio(p.lugar)].filter(Boolean).join(", ")));
  }

  // «Centro»: media llave de cada lado y la final en el medio. Solo si es una llave pareja que
  // termina en un partido y entra entera; si no, hacia la derecha, que en un celular se desliza.
  const kColumna = 190, kPaso = 44;
  function entraAlCentro(filas) {
    const n = filas.length, ancho = 2 * n - 1;
    return n > 1 && filas[n - 1].length === 1 && filas.every((f, i) => f.length === 2 ** (n - 1 - i))
      && document.body.clientWidth - 2 * Math.min(72, Math.max(18, document.body.clientWidth * 0.05)) >= ancho * kColumna + (ancho - 1) * kPaso; // el margen es --lado
  }
  const columna = (d, r, ps, clase, primera) => h("div.ronda" + clase, h("h3", limpio(r.nombre)),
    h("ol", ps.map((p) => h("li" + (p && p.sigue ? ".sigue" : "") + (!primera && p ? ".viene" : ""), p ? cruce(d, p) : null))));

  function llave(e, d) {
    const a = arbolDe(d);
    const todas = (d.rondas || []).filter((r) => (r.partidos || []).length);
    if (!todas.length) return null;
    const desde = Math.min(Math.max(0, Math.floor(a.desde) || 0), todas.length - 1);
    const rondas = todas.slice(desde), filas = enOrden(todas).slice(desde), n = rondas.length;
    const campeon = equipoDe(d, d.campeon);
    const copa = campeon && [camiseta(d, campeon.id), limpio(campeon.nombre)];
    const centro = a.forma === "centro" && entraAlCentro(filas);
    const medio = (i, der) => filas[i].slice(der ? filas[i].length / 2 : 0, der ? undefined : filas[i].length / 2);
    const columnas = !centro
      ? [rondas.map((r, i) => columna(d, r, filas[i], "", i === 0)), campeon && h("div.ronda.copa", h("h3", t("Campeón")), h("ol", h("li", h("p", copa))))]
      : [rondas.slice(0, -1).map((r, i) => columna(d, r, medio(i, false), "", i === 0)),
        h("div.ronda.final", h("h3", limpio(rondas[n - 1].nombre)), h("ol", h("li.viene", h("div", cruce(d, filas[n - 1][0]), campeon && h("p.copa-centro", h("span.oculto-visual", t("Campeón")), copa))))),
        rondas.slice(0, -1).map((r, i) => columna(d, r, medio(i, true), ".espejo", i === 0)).reverse()];
    return [
      // Abierta aparte o adentro de otro sitio, nada más dice de qué torneo es.
      Oficio.sola && h("p.llave-torneo", limpio(d.nombre || e.nombre)),
      h("div.arbol" + (centro ? ".centro" : ""), { tabindex: "0", role: "region", "aria-label": t("Llave del torneo"), "data-foco": "arbol" }, columnas),
      a.tercero && d.tercero && h("div.tercero", h("h3", t("Tercer puesto")), cruce(d, d.tercero)),
      !Oficio.sola && h("p.llave-sola", h("a", { href: Oficio.enlaceSola("llave"), target: "_blank" }, t("Abrir la llave sola"))),
    ];
  }

  // Los colores propios de la llave, solo en su sección: los nombres cortos son los de oficio.css.
  const kColores = { fondo: "--f", tinta: "--t", tenue: "--t2", principal: "--p", sobrePrincipal: "--sp", acento: "--a", sobreAcento: "--sa", tarjeta: "--c", linea: "--l" };
  function luz(c) {
    const [r, g, b] = [1, 3, 5].map((i) => parseInt(c.slice(i, i + 2), 16) / 255).map((x) => (x <= 0.04045 ? x / 12.92 : ((x + 0.055) / 1.055) ** 2.4));
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
  }
  const contraste = (a, b) => (Math.max(luz(a), luz(b)) + 0.05) / (Math.min(luz(a), luz(b)) + 0.05);
  function pintarLlave(d) {
    const s = Oficio.sola === "llave" ? document.documentElement : document.getElementById("llave"), c = arbolDe(d).colores || {};
    if (!s) return;
    const vale = (k) => /^#[0-9a-f]{6}$/i.test(c[k] || "");
    const propios = Object.keys(kColores).every(vale); // a medias no: podría quedar sin contraste
    for (const k in kColores) propios ? s.style.setProperty(kColores[k], c[k]) : s.style.removeProperty(kColores[k]);
    // El color de los trazos: el principal, si se ve sobre ese fondo; si no, el acento.
    propios ? s.style.setProperty("--k", contraste(c.principal, c.fondo) >= 3 ? c.principal : c.acento) : s.style.removeProperty("--k");
    s.classList.toggle("con-colores", propios);
  }

  // --- Las posiciones -----------------------------------------------------------------------------
  function posiciones(e, d) {
    return (d.grupos || []).filter((g) => (g.tabla || []).length).map((g) => h("table",
      h("caption" + (d.grupos.length === 1 ? ".oculto-visual" : ""), limpio(g.nombre)),
      h("thead", h("tr", h("th", { scope: "col" }, h("span.oculto-visual", t("Puesto"))), h("th.eq", { scope: "col" }, t("Equipo")),
        [["PJ", t("Partidos jugados")], ["G", t("Ganados")], ["E", t("Empatados")], ["P", t("Perdidos")], ["GF", t("Goles a favor")], ["GC", t("Goles en contra")],
          ["DIF", t("Diferencia de gol")], ["PTS", t("Puntos")]].map(([k, largo]) => h("th.c-" + k.toLowerCase(), { scope: "col" }, h("abbr", { title: largo }, sigla(k)))))),
      h("tbody", g.tabla.map((f) => h("tr" + (f.clasifica ? ".clasifica" : "") + (f.equipo === seguido && seguido ? ".seguido" : ""),
        h("td.puesto", String(f.pos)), h("th.eq", { scope: "row" }, h("span", camiseta(d, f.equipo), limpio((equipoDe(d, f.equipo) || {}).nombre))),
        h("td.c-pj", String(f.pj)), h("td.c-g", String(f.g)), h("td.c-e", String(f.e)), h("td.c-p", String(f.p)), h("td.c-gf", String(f.gf)), h("td.c-gc", String(f.gc)),
        h("td.c-dif", (f.dif > 0 ? "+" : "") + f.dif), h("td.c-pts", String(f.pts)))))));
  }
  // Las siglas de las columnas también se traducen (PJ es «P» en inglés).
  const sigla = (k) => ({ PJ: t("PJ"), G: t("G"), E: t("E"),
    P: t("P"), GF: t("GF"), GC: t("GC"),
    DIF: t("DIF"), PTS: t("PTS") })[k];

  // --- Los partidos, por día -------------------------------------------------------------------------
  function partidos(e, d) {
    const l = todos(d).filter((p) => !p.libre && (!seguido || esDelSeguido(p)));
    if (!l.length) return seguido && todos(d).length ? h("p", t("Ese equipo todavía no tiene partidos cargados.")) : null;
    const dias = {};
    for (const p of l) (dias[p.dia || ""] = dias[p.dia || ""] || []).push(p);
    return Object.keys(dias).sort((a, b) => (a || "9").localeCompare(b || "9")).map((k) => h("div.jornada",
      h("h3", k ? mayuscula(dia(k)) : t("Sin fecha")),
      h("ul", dias[k].sort((a, b) => (a.hora || "99").localeCompare(b.hora || "99")).map((p) => h("li" + (p.estado === "en_juego" ? ".jugando" : ""),
        h("time", p.hora || "–"),
        h("p.versus", h("span" + (p.ganador === "local" ? ".gana" : ""), nombreDe(d, p, "local")),
          h("b.num", jugado(p) ? p.tantosLocal + " – " + p.tantosVisitante
            : p.motivo && p.empezado ? [p.tantosLocal + " – " + p.tantosVisitante + " ", h("small", t("Suspendido"))]
            : p.motivo ? h("small", t("Suspendido")) : t("vs.")),
          h("span" + (p.ganador === "visitante" ? ".gana" : ""), nombreDe(d, p, "visitante"))),
        h("p.donde", [p.estado === "en_juego" ? tiempoDe(p) : limpio(p.motivo), limpio(p.donde), limpio(p.lugar)].filter(Boolean).join(", ")),
        verPartido(e, d, p) || (porJugar(p) && k) ? verPartido(e, d, p) || alCalendario(e, { titulo: nombreDe(d, p, "local") + " – " + nombreDe(d, p, "visitante"), dia: k, hora: p.hora, minutos: 90, lugar: limpio(p.lugar), detalle: e.nombre }) : h("span"))))));
  }

  /// El partido en el video: el suyo, si lo cargaron, o su minuto en el del evento.
  function verPartido(e, d, p) {
    if (!jugado(p)) return null;
    const u = p.video || (enElMinuto(e, p) || {}).url;
    return u ? h("a.enlace-boton", { href: u, "aria-label": llenar(t("Ver el partido: %1"), nombreDe(d, p, "local") + " – " + nombreDe(d, p, "visitante")) }, t("Ver el partido")) : null;
  }

  // Los calcula el programa (d.goleadores); con uno de antes, que no los manda, se cuentan acá.
  function goleadores(e, d) {
    if (Array.isArray(d.goleadores)) return tabla(d, d.goleadores.map((x) => ({ quien: limpio(x.quien), equipo: x.equipo, n: x.goles })));
    const cuenta = new Map();
    for (const p of todos(d)) for (const g of p.tantos || []) {
      const quien = limpio(g.quien).trim();
      if (!quien || g.tipo === "en_contra") continue;
      const k = quien.toLocaleLowerCase() + "|" + p[g.lado];
      const x = cuenta.get(k) || { quien, equipo: p[g.lado], n: 0 };
      x.n++;
      cuenta.set(k, x);
    }
    return tabla(d, [...cuenta.values()].sort((a, b) => b.n - a.n || a.quien.localeCompare(b.quien)));
  }
  function tabla(d, todos) {
    const l = todos.slice(0, 10);
    if (!l.length) return null;
    return h("ol.goleadores", l.map((x) => h("li", h("b.num", String(x.n)), h("span", x.quien), h("small", limpio((equipoDe(d, x.equipo) || {}).nombre)))));
  }

  // La llave se abre en la ronda que se está jugando. Si la persona la movió, queda donde la dejó.
  let arbol = null, donde = null;
  function abrirLlave(e, d) {
    pintarLlave(d);
    const a = document.querySelector(".arbol");
    if (!a || a === arbol || !a.clientWidth || a.classList.contains("centro")) return;
    arbol = a;
    const rondas = (d.rondas || []).filter((r) => (r.partidos || []).length).slice(Math.max(0, arbolDe(d).desde | 0));
    let i = rondas.findIndex((r) => r.partidos.some((p) => p.estado === "en_juego"));
    if (i < 0) i = rondas.findIndex((r) => r.partidos.some((p) => p.estado !== "final" && !p.libre));
    const ronda = a.children[i < 0 ? a.children.length - 1 : i];
    const lugar = () => (donde !== null ? donde : ronda ? ronda.getBoundingClientRect().left - a.getBoundingClientRect().left + a.scrollLeft - parseFloat(getComputedStyle(a).paddingLeft) : 0);
    a.scrollLeft = lugar();
    for (const ev of ["pointerdown", "wheel", "keydown", "touchstart"]) a.addEventListener(ev, () => { a.dataset.movida = "1"; }, { passive: true });
    a.addEventListener("scroll", () => { if (a.dataset.movida) donde = a.scrollLeft; }, { passive: true });
    if (donde !== null) a.dataset.movida = "1";
  }

  let ancho = 0; // al girar el aparato o agrandar la ventana puede entrar la otra forma
  window.addEventListener("resize", () => { clearTimeout(ancho); ancho = setTimeout(repintar, 200); });

  Oficio.pagina({
    cabeza: (e, d) => {
      const de = (d.nombre && limpio(d.nombre) !== limpio(e.nombre)) ? limpio(d.nombre) : "";
      const x = [de, e.info && e.info.detalle, e.fecha && dia(e.fecha)].filter(Boolean).join(", ");
      return x ? h("span", mayuscula(x)) : null;
    },
    // Recién creado: se dice qué va a haber acá, así quien entra sabe que es la página correcta.
    pronto: (e, d) => (todos(d).length || (e.vivos || []).length ? null : h("p", t("Cuando se carguen los partidos, vas a ver acá la llave, las posiciones y los resultados."))),
    tablero, seguir, llave, posiciones, partidos, goleadores,
    avisos: ficha.avisos, proximos: ficha.proximos, sede: ficha.lugar, anteriores: ficha.anteriores, auspiciantes: ficha.auspiciantes,
  }, abrirLlave);
})();
