// La página de OurAssembly: la convocatoria, el quórum, cada asunto con cómo salió y dónde comprobar
// que el voto entró en la cuenta. Los datos son los de la acreditación (e.oficio, tipo «acreditacion»), que
// ya vienen sin ningún nombre.
"use strict";
(function () {
  const { h, t, llenar, dia, mayuscula, ficha, documentos, alCalendario, repintar, idioma } = Oficio;
  const numero = (x) => Number(x || 0).toLocaleString(idioma(), { maximumFractionDigits: 2 });
  const asuntos = (d) => d.asuntos || [];
  const termino = (e, d) => d.cerrada === true || e.estado === "terminado";
  const abierta = (e) => !!e.votacion && e.votacion.abierta === true && e.votacion.modo === "formal";

  // --- Arriba: qué día es, y lo que se puede hacer en este momento -------------------------------
  // Con el año: una convocatoria se guarda, y al año siguiente hay otra.
  const cuando = (e, d) => (d && d.fecha) || e.fecha || "";
  const fecha = (e, d) => { const f = cuando(e, d); return f ? mayuscula(dia(f)) + (/^\d{4}-/.test(f) ? ", " + f.slice(0, 4) : "") : null; };

  function ahora(e, d) {
    if (d.ensayo) return h("div.tratando", h("p", t("Estamos probando")), h("h2", t("Esto es un ensayo, no la asamblea")), h("p", t("Lo que se vote ahora no vale y se borra.")));
    if (abierta(e)) {
      return h("div.votando", h("p", t("Se está votando")), h("h2", e.votacion.pregunta),
        h("p", llenar(t("Votaron %1 de %2."), e.votacion.votaron || 0, (d.votando && d.votando.presentes) || e.votacion.podian || 0)),
        e.publicoUrl && h("a.boton", { href: e.publicoUrl }, t("Votar")));
    }
    const actual = asuntos(d).find((a) => a.estado === "actual");
    if (actual && !termino(e, d)) return h("div.tratando", h("p", t("Se está tratando")), h("h2", actual.titulo));
    return null;
  }

  // --- La citación: cuándo, dónde y si alcanza ---------------------------------------------------
  function quorum(e, d) {
    if (!d.total || !(d.constituida || d.presentes || d.representados)) return null;
    const estan = (d.presentes || 0) + (d.representados || 0);
    const donde = d.porUnidad ? t("de %1 unidades") : t("de %1 miembros");
    return h("div.quorum",
      h("h3", d.hayQuorum ? t("Hay quórum") : t("Todavía falta quórum")),
      h("p.quorum-cuenta", h("b.num", String(estan)), " " + llenar(donde, d.total)),
      h("div.barra", { "aria-hidden": "true" },
        h("i", { estilo: { "--ancho": Math.min(100, d.porcentaje || 0) + "%" } }),
        d.necesario > 0 && h("u", { estilo: { "--marca": Math.min(100, d.necesario) + "%" } })),
      h("p.tenue", llenar(t("Está el %1 %."), numero(d.porcentaje)) + (d.necesario > 0 ? " " + llenar(d.masUno ? t("Hace falta más del %1 %.") : t("Hace falta el %1 %."), numero(d.necesario)) : "")),
      d.constituida && h("p", llenar(d.constituida.segunda ? t("Empezó a las %1, en segunda convocatoria.") : t("Empezó a las %1, en primera convocatoria."), d.constituida.hora)));
  }
  function citacion(e, d) {
    const lugar = d.lugar || ((e.info || {}).lugar || {}).nombre || "";
    const horas = [d.primeraHora && h("div", h("dt", d.segundaHora ? t("Primera convocatoria") : t("Hora")), h("dd.num", d.primeraHora)),
      d.segundaHora && h("div", h("dt", t("Segunda convocatoria")), h("dd.num", d.segundaHora))].filter(Boolean);
    const falta = !d.constituida && !termino(e, d);
    const q = quorum(e, d);
    if (!horas.length && !lugar && !q) return null;
    return [horas.length > 0 && h("dl.horas", horas), lugar && h("p.lugar-asamblea", lugar),
      falta && cuando(e, d) && alCalendario(e, { titulo: e.nombre, dia: cuando(e, d), hora: d.primeraHora, minutos: 120, lugar }, t("Agendar la asamblea")), q];
  }

  // --- Los asuntos ---------------------------------------------------------------------------------
  function cuenta(a) {
    if (a.repartoReservado) return h("div.cuenta-votos", h("p.tenue", t("Fue secreta y votaron muy pocos: no se muestra cuántos votos tuvo cada opción, porque se sabría quién votó qué.")));
    if (!a.votos) return a.pesoReservado ? h("div.cuenta-votos", h("p.tenue", t("Se decidió por coeficiente. Como es secreta, no se muestra cuánto sumó cada opción: se sabría quién votó qué."))) : null;
    const v = a.votos, p = v.porcentajes;
    const filas = [[t("A favor"), v.si, p && p.si, "si"], [t("En contra"), v.no, p && p.no, "no"], [t("Abstenciones"), v.abstenciones, p && p.abstenciones, "abst"]];
    const pesa = !!p && (p.si + p.no + p.abstenciones) > 0;
    // Con coeficiente, la barra mide el porcentaje que tiene escrito al lado (sobre la base de su mayoría), no
    // la parte de lo que se votó: 20,84 % con nadie en contra no es una barra llena.
    const total = filas.reduce((s, f) => s + (f[1] || 0), 0) || 1;
    return h("div.cuenta-votos", filas.map((f) => h("div.fila-voto." + f[3], h("span", f[0]),
      h("div.barra", { "aria-hidden": "true" }, h("i", { estilo: { "--ancho": Math.round(Math.min(100, pesa ? f[2] || 0 : ((f[1] || 0) / total) * 100)) + "%" } })),
      h("b.num", String(f[1] || 0), pesa && h("small", numero(f[2]) + " %")))),
      pesa && h("p.tenue", p.sobre === "todos" ? t("Los porcentajes son del coeficiente de todos los miembros, deban o no.")
        : p.sobre === "miembros" ? t("Los porcentajes son del coeficiente de los miembros que pueden votar.")
        : t("Los porcentajes son del coeficiente de los presentes o representados.")),
      a.pesoReservado && h("p.tenue", t("Se decidió por coeficiente. Como es secreta, no se muestra cuánto sumó cada opción: se sabría quién votó qué.")));
  }
  function pendiente(a, fin) {
    if (a.estado === "actual") return t("Ahora");
    if (fin) return t("No se trató");
    if (a.tipo === "informe") return t("Se informa, no se vota");
    const como = a.tipo === "eleccion" ? t("Se elige a alguien.") : a.aprueba ? llenar(t("Para aprobar: %1."), a.aprueba) : "";
    return [como, a.secreta && t("Voto secreto.")].filter(Boolean).join(" ");
  }
  function lista(e, d) {
    const fin = termino(e, d);
    return asuntos(d).length ? h("ol.asuntos", asuntos(d).map((a) => h("li" + (a.estado === "actual" && !fin ? ".actual" : ""),
      h("div.asunto", h("h3", a.titulo),
        a.resultado ? h("p.veredicto" + (/^(aprobado|rechazado|empate)$/.test(a.veredicto) ? "." + a.veredicto : ""), a.resultado) : h("p.tenue", pendiente(a, fin)),
        cuenta(a))))) : null;
  }

  // --- El comprobante: cada uno busca el suyo; no dice qué votó y no sale del teléfono -------------
  let buscado = "";
  const limpio = (s) => String(s || "").toUpperCase().replace(/[^0-9A-Z]/g, "");
  function comprobante(e, d) {
    const con = asuntos(d).filter((a) => (a.comprobantes || []).length);
    if (!con.length) return null;
    const b = limpio(buscado);
    const en = b.length >= 6 ? con.find((a) => a.comprobantes.some((c) => limpio(c) === b)) : null;
    return [h("p", t("Al votar, tu teléfono mostró un comprobante. Escribilo y te decimos en qué votación está. No dice qué votaste, y lo que escribas no sale de tu teléfono.")),
      h("form.buscar", { al: { submit: (ev) => { ev.preventDefault(); buscado = ev.target.elements.c.value; repintar(); } } },
        h("label", { for: "buscar-comprobante" }, t("Tu comprobante")),
        h("div", h("input", { id: "buscar-comprobante", name: "c", value: buscado, autocomplete: "off", autocapitalize: "characters", spellcheck: "false", placeholder: "4538-1262", "data-foco": "comprobante" }),
          h("button.boton", { type: "submit", "data-foco": "buscar" }, t("Buscar")))),
      b && h("p.hallado" + (en ? ".si" : ""), { role: "status" }, en ? llenar(t("Tu voto entró en la cuenta de «%1»."), en.titulo) : t("No aparece. Revisá que esté completo; si está bien escrito, avisá a la administración."))];
  }

  function participar(e, d) {
    if (termino(e, d)) return null;
    return [h("ol.pasos",
      h("li", h("b", t("En la sala")), h("p", t("Decí tu nombre o tu unidad en la puerta. Te dan un código para votar con tu teléfono; si no trajiste uno, votás en la mesa."))),
      h("li", h("b", t("Desde lejos")), h("p", t("Pedile a la administración tu enlace para entrar a la sala y tu enlace para votar. Son personales: no los pases."))),
      h("li", h("b", t("Si no podés ir")), h("p", t("Dale tu poder a otra persona, por escrito, y avisá antes. Fijate en el estatuto cuántos puede traer cada uno.")))),
      e.publicoUrl && h("div.botones", h("a.boton.segundo", { href: e.publicoUrl }, t("Abrir la página para votar")))];
  }

  Oficio.pagina({
    fecha, ahora, citacion, participar, comprobante,
    "titulo-asuntos": (e, d) => (asuntos(d).length ? h("span", termino(e, d) ? t("Qué se decidió") : t("Qué se va a decidir")) : null),
    asuntos: lista,
    documentos: (e) => documentos(e.documentos || []),
    avisos: ficha.avisos, proximas: ficha.proximos, anteriores: ficha.anteriores,
  });
})();
