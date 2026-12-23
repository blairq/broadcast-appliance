// La página de OurMatch: el partido que se juega, la llave, las posiciones y los partidos.
// Los datos son los del torneo del programa (e.oficio, tipo «torneo»).
"use strict";
(function () {
  const { h, t, llenar, dia, mayuscula, hoy, guardado, guardar, ficha, alCalendario, repintar, reloj, instante } = Oficio;
  const limpio = (s) => String(s || "").replace(/[‹›]/g, "");

  /// Todos los partidos, con dónde van: la ronda o el grupo.
  function todos(d) {
    const l = [];
    for (const g of d.grupos || []) for (const p of g.partidos || []) l.push(Object.assign({ donde: g.nombre }, p));
    for (const r of d.rondas || []) for (const p of r.partidos || []) l.push(Object.assign({ donde: r.nombre }, p));
    if (d.tercero) l.push(Object.assign({ donde: t("Tercer puesto") }, d.tercero));
    return l;
  }
  const equipoDe = (d, id) => (d.equipos || []).find((x) => x.id === id) || null;
  const nombreDe = (d, p, lado) => limpio((equipoDe(d, p[lado]) || {}).nombre || p[lado + "Texto"]);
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
  function autores(p) {
    const de = (l) => (p.tantos || []).filter((x) => x.lado === l && x.quien).map((x) => limpio(x.quien) + (x.minuto ? " " + x.minuto + "’" : ""));
    const a = de("local"), b = de("visitante");
    return a.length || b.length ? h("div.autores", h("p", a.join(", ")), h("p", b.join(", "))) : null;
  }
  function tablero(e, d) {
    const l = todos(d);
    const enJuego = l.find((p) => p.id === d.enJuego) || l.find((p) => p.estado === "en_juego");
    const campeon = equipoDe(d, d.campeon);
    if (enJuego) return marcador(d, enJuego, h("p.tiempo.en-juego", [limpio(enJuego.tiempo) || t("En juego"), enJuego.donde].filter(Boolean).join(" · ")));
    if (campeon) return h("div.campeon", h("p", t("Campeón")), h("strong", camiseta(d, campeon.id), limpio(campeon.nombre)));
    const conHora = l.filter((p) => !jugado(p) && !p.libre && p.dia).sort((a, b) => (a.dia + a.hora).localeCompare(b.dia + b.hora));
    const prox = conHora.find((p) => (instante(p.dia, p.hora || "23:59", e.huso) || 0) > BAEvento.ahora() - 3600000);
    if (prox) {
      const ms = instante(prox.dia, prox.hora, e.huso);
      return marcador(d, prox, h("p.tiempo", mayuscula(prox.dia === hoy(e) ? t("Hoy") : dia(prox.dia, true)) + (prox.hora ? ", " + prox.hora : "")),
        ms > BAEvento.ahora() && ms - BAEvento.ahora() < 86400000 ? h("p.falta", t("Falta") + " ", reloj(ms, "0:00")) : null);
    }
    const fin = l.filter((p) => p.estado === "final" && !p.libre);
    if (fin.length) { const u = fin[fin.length - 1]; return marcador(d, u, h("p.tiempo", [t("Final"), u.donde].filter(Boolean).join(" · "))); }
    return null;
  }
  function marcador(d, p, arriba, abajo) {
    const va = jugado(p);
    return h("div.marcador", { "aria-live": va ? "polite" : null }, arriba,
      h("div.resultado", lado(d, p, "local"),
        h("p.cuenta", va ? [h("b", String(p.tantosLocal)), h("span", { "aria-hidden": "true" }, "–"), h("b", String(p.tantosVisitante))] : h("span.contra", t("vs."))),
        lado(d, p, "visitante")),
      p.penales && h("p.penales", llenar(t("Penales: %1 a %2"), p.penales.local, p.penales.visitante)), autores(p), abajo);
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
  function cruce(d, p) {
    const fila = (l) => {
      const gana = p.ganador === l, pierde = p.ganador && !gana && p.ganador !== "empate";
      return h("div.cruce-equipo" + (gana ? ".gana" : pierde ? ".pierde" : "") + (p[l] ? "" : ".a-definir") + (p[l] && p[l] === seguido ? ".seguido" : ""),
        camiseta(d, p[l]), h("span.cruce-nombre", nombreDe(d, p, l)),
        jugado(p) && !p.libre && h("b.num", String(tantos(p, l)), p.penales && h("small", { "aria-label": llenar(t("%1 en penales"), p.penales[l]) }, "(" + p.penales[l] + ")")),
        gana && h("span.oculto-visual", t("pasa de ronda")));
    };
    return h("article.cruce" + (p.estado === "en_juego" ? ".jugando" : "") + (esDelSeguido(p) ? ".camino" : ""),
      fila("local"), p.libre ? h("div.cruce-equipo.a-definir", h("span.cruce-nombre", t("Pasa sin jugar"))) : fila("visitante"),
      h("p.cruce-pie", p.estado === "en_juego" ? h("strong", limpio(p.tiempo) || t("En juego"))
        : p.estado === "final" ? (p.libre ? "" : t("Final")) : [p.dia && mayuscula(dia(p.dia, true)), p.hora, limpio(p.lugar)].filter(Boolean).join(", ")));
  }
  function llave(e, d) {
    const rondas = (d.rondas || []).filter((r) => (r.partidos || []).length);
    if (!rondas.length) return null;
    const filas = enOrden(rondas);
    const campeon = equipoDe(d, d.campeon);
    return [
      h("div.arbol", { tabindex: "0", role: "region", "aria-label": t("Llave del torneo"), "data-foco": "arbol" },
        rondas.map((r, i) => h("div.ronda", h("h3", limpio(r.nombre)),
          h("ol", filas[i].map((p) => h("li" + (p && p.sigue ? ".sigue" : "") + (i > 0 && p ? ".viene" : ""), p ? cruce(d, p) : null))))),
        campeon && h("div.ronda.copa", h("h3", t("Campeón")), h("ol", h("li", h("p", camiseta(d, campeon.id), limpio(campeon.nombre)))))),
      d.tercero && h("div.tercero", h("h3", t("Tercer puesto")), cruce(d, d.tercero)),
    ];
  }

  // --- Las posiciones -----------------------------------------------------------------------------
  function posiciones(e, d) {
    return (d.grupos || []).filter((g) => (g.tabla || []).length).map((g) => h("table",
      h("caption", limpio(g.nombre)),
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
          h("b.num", jugado(p) ? p.tantosLocal + " – " + p.tantosVisitante : t("vs.")),
          h("span" + (p.ganador === "visitante" ? ".gana" : ""), nombreDe(d, p, "visitante"))),
        h("p.donde", [p.estado === "en_juego" ? limpio(p.tiempo) || t("En juego") : "", limpio(p.donde), limpio(p.lugar)].filter(Boolean).join(", ")),
        !jugado(p) && k ? alCalendario(e, { titulo: nombreDe(d, p, "local") + " – " + nombreDe(d, p, "visitante"), dia: k, hora: p.hora, minutos: 90, lugar: limpio(p.lugar), detalle: e.nombre }) : h("span"))))));
  }

  function goleadores(e, d) {
    const cuenta = new Map();
    for (const p of todos(d)) for (const g of p.tantos || []) {
      const quien = limpio(g.quien).trim();
      if (!quien) continue;
      const k = quien.toLocaleLowerCase() + "|" + p[g.lado];
      const x = cuenta.get(k) || { quien, equipo: p[g.lado], n: 0 };
      x.n++;
      cuenta.set(k, x);
    }
    const l = [...cuenta.values()].sort((a, b) => b.n - a.n || a.quien.localeCompare(b.quien)).slice(0, 10);
    if (!l.length) return null;
    return h("ol.goleadores", l.map((x) => h("li", h("b.num", String(x.n)), h("span", x.quien), h("small", limpio((equipoDe(d, x.equipo) || {}).nombre)))));
  }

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
  });
})();
