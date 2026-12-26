// La página de OurCouncil: qué se decide, qué se decidió y cómo votó cada banca.
// Los expedientes son los de la sesión (e.oficio, tipo «expedientes»); lo de las sesiones
// anteriores que Secretaría publicó está en decisiones.json, al lado de esta página.
"use strict";
(function () {
  const { h, t, llenar, dia, mayuscula, ficha, alCalendario, repintar, reloj, instante, documentos } = Oficio;

  // --- Los expedientes --------------------------------------------------------------------------
  const deHoy = (d) => d.expedientes || [];
  const resuelto = (x) => (x.votos ? (aprobado(x) ? "si" : "no") : x.estado === "votado" ? "otro" : x.estado || "pendiente");
  const aprobado = (x) => (typeof x.aprobado === "boolean" ? x.aprobado : x.votos.si > x.votos.no);
  /// `fin`: la sesión ya terminó, así que nada «se trata ahora».
  function comoQuedo(x, fin) {
    let r = resuelto(x);
    if (r === "sin_decir") return ""; // se trató en sesión reservada
    if (fin && r === "pendiente") return t("Quedó sin tratar");
    if (fin && r === "en_tratamiento") r = "tratado";
    return { si: t("Aprobado"), no: t("Rechazado"), en_tratamiento: t("Se trata ahora"), comision: t("A comisión"), retirado: t("Retirado"),
      tratado: t("Tratado, sin votar"), otro: x.resultado || t("Votado") }[r] || t("Todavía no se trató");
  }
  const desempate = (x) => llenar(aprobado(x) ? t("Empate %1 a %2. Desempató la presidencia: aprobado.") : t("Empate %1 a %2. Desempató la presidencia: rechazado."), x.votos.si, x.votos.no);
  const MAYORIAS = () => ({
    simple: t("Hacían falta más votos a favor que en contra."),
    absoluta: t("Hacía falta más de la mitad de los presentes."),
    absoluta_miembros: t("Hacía falta más de la mitad de todos los integrantes."),
    dos_tercios_presentes: t("Hacían falta dos tercios de los presentes."),
    dos_tercios_miembros: t("Hacían falta dos tercios de todos los integrantes."),
    tres_cuartos_presentes: t("Hacían falta tres cuartos de los presentes."),
    tres_cuartos_miembros: t("Hacían falta tres cuartos de todos los integrantes."),
  });

  /// Con el año cuando no es este: lo decidido se busca durante años.
  const conAnio = (d) => dia(d) + (String(d || "").slice(0, 4) === String(new Date(BAEvento.ahora()).getFullYear()) ? "" : " (" + String(d).slice(0, 4) + ")");

  // --- El plano de bancas -----------------------------------------------------------------------
  // El mismo de la mesa: la presidencia abajo al centro y cada banca donde está en la sala (x, y); si no
  // lo tiene, cada fila es un arco (o una grilla).
  function lugares(r) {
    const F = r.filas, C = r.columnas, l = [];
    if (r.distribucion === "hemiciclo") {
      const r0 = Math.max((1.4 * C) / Math.PI, 1.4), m = 0.6;
      for (const b of r.bancas) {
        if (typeof b.x === "number" && typeof b.y === "number") { l.push([b, b.x, b.y]); continue; }
        const radio = r0 + 1.32 * b.fila, ang = Math.PI * (1 - (b.columna + 0.5) / C);
        l.push([b, radio * Math.cos(ang), -radio * Math.sin(ang)]);
      }
      if (r.presidencia) l.push([r.presidencia, 0, 0]);
      // El recuadro, el de las bancas: la sala puede ser de cualquier forma.
      const xs = l.map((q) => q[1]), ys = l.map((q) => q[2]), x0 = Math.min(...xs) - m, y0 = Math.min(...ys) - m;
      return { l, vb: [x0, y0, Math.max(...xs) + m - x0, Math.max(...ys) + m - y0] };
    }
    for (const b of r.bancas) l.push([b, b.columna * 1.2, (b.fila + (r.presidencia ? 1.4 : 0)) * 1.2]);
    if (r.presidencia) l.push([r.presidencia, ((C - 1) * 1.2) / 2, 0]);
    return { l, vb: [-0.6, -0.6, (C - 1) * 1.2 + 1.2, (F - 1 + (r.presidencia ? 1.4 : 0)) * 1.2 + 1.2] };
  }
  /// `marca(banca)` → «si», «no», «abstencion», «ausente», «presente» o «vacia». `rotulo`: lo que oye quien no ve.
  function plano(a, marca, rotulo, sinVacias) {
    const r = a && a.recinto;
    if (!r || !(r.filas > 0) || !(r.columnas > 0) || !(r.bancas || []).length || r.distribucion === "lista") return null;
    const { l, vb } = lugares(r);
    return h("svg.plano", { viewBox: vb.map((n) => n.toFixed(2)).join(" "), role: "img", "aria-label": rotulo },
      l.map(([b, x, y]) => {
        const m = marca(b);
        if (sinVacias && m === "vacia") return null;
        const f = (n) => n.toFixed(2);
        return h("g.b-" + m, h("circle", { cx: f(x), cy: f(y), r: 0.42 }),
          m === "no" && h("path", { d: `M${f(x - 0.17)} ${f(y - 0.17)}l.34 .34m0 -.34l-.34 .34` }),
          m === "abstencion" && h("path", { d: `M${f(x - 0.2)} ${f(y)}h.4` }));
      }));
  }

  // --- Cómo votó cada banca ---------------------------------------------------------------------
  function votacion(e, x) {
    if (!x.nominal || !x.nominal.length) return x.votos ? h("p.tenue", t("Se votó sin registrar el voto de cada banca.")) : null;
    const de = (v) => x.nominal.filter((n) => n.voto === v);
    const grupo = (v, titulo) => {
      const l = de(v);
      return l.length ? h("div.grupo", h("h4", h("i.marca.b-" + v, { "aria-hidden": "true" }), titulo + " (" + l.length + ")"),
        h("ul", l.map((n) => h("li", n.nombre, n.bloque && h("span", n.bloque))))) : null;
    };
    const porBanca = {};
    for (const n of x.nominal) porBanca[n.banca] = n.voto;
    return [
      plano(e.asamblea, (b) => { const v = porBanca[b.banca]; return v === "no_participa" ? "ausente" : v || "vacia"; },
        llenar(t("Cómo votó cada banca: %1 a favor, %2 en contra, %3 abstenciones"), x.votos.si, x.votos.no, x.votos.abstenciones), true),
      h("div.grupos", grupo("si", t("A favor")), grupo("no", t("En contra")), grupo("abstencion", t("Abstenciones")),
        grupo("no_participa", t("No participaron")), grupo("ausente", t("Ausentes"))),
    ];
  }

  // Los abiertos: si la lista se rehace mientras alguien lee, siguen abiertos.
  const abiertos = new Set();
  function expediente(e, x, sesion) {
    const id = (sesion ? sesion.dia + "/" : "") + (x.id || x.numero);
    const fin = !!sesion || termino(e);
    const r = fin && x.estado === "en_tratamiento" && !x.votos ? "tratado" : resuelto(x);
    const docs = (e.documentos || []).filter((d) => (sesion ? (x.documentos || []).includes(d.id) : (d.puntos || []).map((n) => "p" + n).includes(x.id)));
    const yaSeVoto = !!x.votos;
    const video = x.video && /^[\w-]{6,20}$/.test(x.video.youtube || "") ? "https://www.youtube.com/watch?v=" + x.video.youtube + "&t=" + (+x.video.s || 0) + "s" : "";
    const detalle = [
      x.autor && h("p", h("b", t("Lo presentó") + " "), x.autor),
      x.comision && h("p", h("b", t("Pasó por") + " "), x.comision),
      yaSeVoto && !x.desempate && !(r === "no" && x.votos.si > x.votos.no) && MAYORIAS()[x.mayoria] && h("p", MAYORIAS()[x.mayoria]),
      votacion(e, x),
      docs.length ? documentos(docs) : null,
      video && h("a.boton.segundo", { href: video }, t("Ver ese momento de la sesión")),
      x.numero && enlace(x),
    ].flat(Infinity).filter(Boolean);
    const cabeza = [
      r !== "sin_decir" && h("span.quedo.q-" + r, comoQuedo(x, fin), yaSeVoto && h("span.num", llenar(t("%1 a %2"), x.votos.si, x.votos.no))),
      h("span.que", h("b", x.titulo), x.resumen && h("span", x.resumen),
        yaSeVoto && x.desempate && h("span", desempate(x)),
        // Más a favor que en contra y rechazado: se explica sin tener que abrirlo.
        yaSeVoto && r === "no" && x.votos.si > x.votos.no && MAYORIAS()[x.mayoria] && h("span", h("b.no-alcanzo", t("No alcanzó.") + " "), MAYORIAS()[x.mayoria]), x.numero && h("small", llenar(t("Expediente %1"), x.numero))),
    ];
    return h("li.exp" + (r === "en_tratamiento" ? ".ahora-mismo" : ""), detalle.length > (x.numero ? 1 : 0)
      ? h("details", { open: abiertos.has(id), "data-id": id, al: { toggle: (ev) => { if (ev.target.open) abiertos.add(id); else abiertos.delete(id); } } },
        h("summary", { "data-foco": id }, cabeza), h("div.detalle", detalle))
      : h("div.sin-detalle", cabeza));
  }
  function enlace(x) {
    const b = h("button.enlace-boton", { type: "button", al: { click: async () => {
      const u = location.href.split("#")[0] + "#buscar=" + encodeURIComponent(x.numero);
      try { await navigator.clipboard.writeText(u); b.textContent = t("Enlace copiado"); setTimeout(() => { b.textContent = t("Copiar el enlace"); }, 2500); }
      catch (err) { location.hash = "buscar=" + encodeURIComponent(x.numero); }
    } } }, t("Copiar el enlace"));
    return b;
  }

  // --- Buscar: en la sesión de hoy y en las que ya pasaron ---------------------------------------
  let anteriores = [], busca = "";
  const llano = (s) => String(s || "").normalize("NFD").replace(/\p{M}/gu, "").toLocaleLowerCase();
  const palabras = () => llano(busca).split(/[^\p{L}\p{N}]+/u).filter(Boolean);
  const coincide = (x, ps) => { const s = llano([x.numero, x.titulo, x.resumen, x.autor, x.comision, comoQuedo(x)].join(" ")); return ps.every((p) => s.includes(p)); };
  const deLaDireccion = () => { const m = /^#buscar=(.*)$/.exec(location.hash); try { return m ? decodeURIComponent(m[1]) : ""; } catch (err) { return ""; } };
  busca = deLaDireccion();
  window.addEventListener("hashchange", () => {
    if (!location.hash.startsWith("#buscar=")) return;
    busca = deLaDireccion();
    const i = document.getElementById("buscar");
    if (i) i.value = busca;
    repintar();
  });

  async function traerAnteriores() {
    try {
      const r = await fetch("decisiones.json", { cache: "no-cache" });
      if (!r.ok) return;
      const l = (await r.json()).sesiones;
      anteriores = Array.isArray(l) ? l.filter((s) => (s.expedientes || []).length) : [];
      repintar();
    } catch (err) { /* sin sesiones anteriores: se busca en la de hoy */ }
  }

  function buscar(e, d) {
    if (deHoy(d).length + anteriores.length === 0) return null;
    const i = h("input", { id: "buscar", type: "search", value: busca, autocomplete: "off", enterkeyhint: "search", "data-foco": "buscar",
      placeholder: t("Tu calle, un tema o un número"), al: { input: (ev) => { busca = ev.target.value; repintar(); } } });
    return [h("label", { for: "buscar" }, t("¿Qué querés saber?")), i];
  }
  // --- Los votos en una planilla, para quien los quiera contar ------------------------------------
  /// Un renglón por banca y por expediente votado.
  function planilla(sesiones) {
    const VOTOS = { si: t("A favor"), no: t("En contra"), abstencion: t("Abstención"), ausente: t("Ausente") };
    const filas = [[t("Día"), t("Expediente"), t("Título"), t("Resultado"), t("Integrante"), t("Bloque"), t("Voto")]];
    for (const s of sesiones)
      for (const x of s.expedientes)
        for (const n of x.nominal || []) filas.push([s.dia, x.numero, x.titulo, comoQuedo(x, true) + (x.desempate ? " (" + t("desempató la presidencia") + ")" : ""), n.nombre, n.bloque, VOTOS[n.voto] || n.voto]);
    return filas;
  }
  function bajarVotos(sesiones, nombre) {
    const filas = planilla(sesiones);
    if (filas.length < 2) return null;
    return h("button.enlace-boton", { type: "button", al: { click: () => {
      const celda = (v) => '"' + String(v == null ? "" : v).replace(/^(?=[=+\-@\t\r])/, "'").replace(/"/g, '""') + '"';
      // Un texto que empieza como fórmula no se ejecuta al abrir la planilla. El BOM: sin él, Excel abre mal los acentos.
      const u = URL.createObjectURL(new Blob(["\ufeff" + filas.map((f) => f.map(celda).join(",")).join("\r\n")], { type: "text/csv;charset=utf-8" }));
      const a = h("a", { href: u, download: nombre + ".csv" });
      document.body.append(a); a.click(); a.remove();
      setTimeout(() => URL.revokeObjectURL(u), 10000);
    } } }, t("Bajar los votos en una planilla"));
  }
  const lista = (e, l, sesion) => h("ul.lista", l.map((x) => expediente(e, x, sesion)));
  const titulo = (s) => h("h3.de-sesion", s.nombre, s.dia && h("time", { datetime: s.dia }, mayuscula(conAnio(s.dia))));

  function expedientes(e, d) {
    const ps = palabras(), hoy = deHoy(d);
    if (!ps.length) {
      const nota = anteriores.length ? h("p.nota", llenar(t("La búsqueda también mira las sesiones anteriores, desde el %1."), conAnio(anteriores[anteriores.length - 1].dia))) : null;
      if (hoy.length) return [h("h2", termino(e) ? t("Lo que se decidió") : t("Lo que se decide")), lista(e, hoy), bajarVotos([{ dia: e.fecha, expedientes: hoy }], "votos-" + (e.fecha || "sesion")), nota];
      const s = anteriores[0];
      return s ? [h("h2", t("La última sesión")), titulo(s), lista(e, s.expedientes, s), bajarVotos([s], "votos-" + (s.dia || "sesion")), nota] : null;
    }
    const deAhora = hoy.filter((x) => coincide(x, ps));
    const antes = anteriores.map((s) => ({ s, l: s.expedientes.filter((x) => coincide(x, ps)) })).filter((x) => x.l.length);
    const n = deAhora.length + antes.reduce((a, x) => a + x.l.length, 0);
    if (!n && !hoy.length && !anteriores.length) return null;
    return [
      h("h2.hallados", { role: "status" }, n ? llenar(t("Encontrados: %1"), n) : t("No encontramos nada con esas palabras")),
      !n && h("p", t("Probá con una sola palabra, por ejemplo el nombre de la calle sin «calle».")),
      deAhora.length ? [titulo({ nombre: t("Esta sesión"), dia: e.fecha }), lista(e, deAhora)] : null,
      antes.slice(0, 30).map((x) => [titulo(x.s), lista(e, x.l, x.s)]),
      bajarVotos([{ dia: e.fecha, expedientes: deAhora }, ...antes.map((x) => ({ dia: x.s.dia, expedientes: x.l }))], "votos"),
    ];
  }

  // --- Cómo está la sesión ----------------------------------------------------------------------
  const sesionDe = (e) => (e.asamblea && e.asamblea.sesion) || {};
  const termino = (e) => e.estado === "terminado" || sesionDe(e).estado === "levantada";
  const presentes = (e) => {
    const a = e.asamblea;
    if (!a || !a.total || !sesionDe(e).estado) return null;
    const q = a.quorum;
    return h("p.presentes", llenar(t("Presentes: %1 de %2."), a.presentes || 0, a.total) + " " + (q ? (q.hay ? t("Hay quórum.") : t("No hay quórum.")) : ""));
  };
  const mirar = (e) => ((e.vivos || []).length ? h("a.boton", { href: "#vivo" }, t("Mirar en vivo")) : null);

  function ahora(e, d) {
    const s = sesionDe(e), a = e.asamblea || {}, l = deHoy(d);
    if (termino(e)) {
      const n = (r) => l.filter((x) => resuelto(x) === r).length;
      const cuentas = [["si", t("Aprobados")], ["no", t("Rechazados")], ["comision", t("A comisión")]].filter(([r]) => n(r));
      return [h("h2", t("La sesión terminó")), cuentas.length ? h("dl.cuentas", cuentas.map(([r, x]) => h("div", h("dd.num", String(n(r))), h("dt", x)))) : null];
    }
    if (s.estado === "intermedio") {
      return [h("h2", t("Cuarto intermedio")),
        h("p.grande", s.vuelveMs > BAEvento.ahora() ? llenar(t("La sesión sigue a las %1."), BAEvento.hora(s.vuelveMs)).replace(/\.\.$/, ".") : t("La sesión sigue en un rato.")), presentes(e)];
    }
    if (s.estado === "reservada") {
      return [h("h2", t("Sesión reservada")), h("p.grande", t("El cuerpo resolvió tratar un tema sin público. La transmisión vuelve cuando termine."))];
    }
    if (s.estado === "abierta") {
      const p = a.punto, x = p && l.find((y) => y.id === "p" + p.n), o = e.oradores || {};
      return [h("p.que-pasa.estado.en_vivo", s.vota ? t("Se está votando") : p ? t("Se está tratando") : t("En sesión")),
        h("h2", s.vota || (p ? p.titulo : t("La sesión está abierta"))),
        !s.vota && x && x.resumen ? h("p.grande", x.resumen) : null,
        o.habla && !s.vota ? h("p.habla", h("b", o.habla.nombre), [o.habla.cargo, o.habla.bloque].filter(Boolean).map((y) => h("span", y)),
          o.asignadoSeg > 0 && o.hastaMs > BAEvento.ahora() ? h("span", t("le quedan") + " ", reloj(o.hastaMs, "0:00")) : null) : null,
        h("div.abajo", mirar(e), presentes(e))];
    }
    if (e.estado === "en_vivo" || e.estado === "pausa") return [h("h2", t("La sesión está por empezar")), h("div.abajo", mirar(e))];
    const ms = e.inicioMs || 0;
    if (!e.fecha && !ms) return l.length ? null : h("p.grande", t("Cuando se convoque la próxima sesión, vas a ver acá el día y lo que se va a decidir."));
    const hora = ms ? new Intl.DateTimeFormat("en-GB", { hour: "2-digit", minute: "2-digit", timeZone: e.huso || undefined }).format(new Date(ms)) : "";
    const falta = ms - BAEvento.ahora();
    return [h("h2", mayuscula(dia(e.fecha)) + (hora ? ", " + BAEvento.hora(ms) : "")),
      falta > 0 && falta < 86400000 ? h("p.grande", t("Empieza en") + " ", reloj(ms, t("unos minutos"))) : null,
      l.length ? h("p.grande", llenar(t("Temas para tratar: %1"), l.length)) : null,
      h("div.abajo", alCalendario(e, { titulo: e.nombre, dia: e.fecha, hora, minutos: 180, lugar: [(e.info || {}).lugar, (e.info || {}).direccion].filter(Boolean).join(", ") }, t("Agendarla")))];
  }

  function sala(e) {
    const a = e.asamblea;
    if (!a || !sesionDe(e).estado || termino(e) || !(a.integrantes || []).length) return null;
    const faltan = a.integrantes.filter((i) => !i.presente && i.banca), lejos = a.integrantes.filter((i) => i.lugar === "remoto");
    return [plano(a, (b) => (!b.nombre ? "vacia" : b.habla ? "habla" : b.presente ? "presente" : "ausente"), llenar(t("Presentes: %1 de %2."), a.presentes || 0, a.total || 0)),
      a.recinto && a.integrantes.some((i) => i.habla) ? h("p.tenue", t("El borde rojo marca a quien tiene la palabra.")) : null,
      (a.bloques || []).length ? h("ul.bloques", a.bloques.map((b) => h("li", h("span", b.bloque), h("b.num", llenar(t("%1 de %2"), b.presentes, b.total))))) : null,
      lejos.length ? h("p", h("b", t("Por videollamada:") + " "), lejos.map((i) => i.nombre).join(", ")) : null,
      faltan.length ? h("p", h("b", t("Ausentes:") + " "), faltan.map((i) => i.nombre).join(", ")) : null];
  }

  Oficio.pagina({
    cabeza: (e) => {
      const c = e.asamblea && e.asamblea.cuerpo;
      const de = (e.info || {}).detalle || e.bajada || "";
      const x = [c && !llano(e.nombre + " " + de).includes(llano(c)) ? c : "", de].filter(Boolean).join(". ");
      return x ? h("span", x) : null;
    },
    ahora, buscar, expedientes, sala,
    audiencia: ficha.inscripcion,
    avisos: ficha.avisos,
    // Los de un expediente van con él, también si es de una sesión que ya pasó.
    documentos: (e) => {
      const suyos = new Set(anteriores.flatMap((s) => s.expedientes.flatMap((x) => x.documentos || [])));
      return documentos((e.documentos || []).filter((d) => !(d.puntos || []).length && !suyos.has(d.id)));
    },
    proximas: ficha.proximos, anteriores: ficha.anteriores, sede: ficha.lugar, enlaces: ficha.enlaces,
  });
  traerAnteriores();
})();
