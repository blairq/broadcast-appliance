// La carta del cliente: los mismos datos y las mismas reglas que las teles (cartelera.js).
"use strict";
(function () {
  const { h, t, llenar, ficha, repintar } = Oficio;
  const C = window.Cartelera;
  const dias = () => [t("lun"), t("mar"), t("mié"), t("jue"), t("vie"), t("sáb"), t("dom")];
  let contesto = Date.now();
  // Un precio que puede estar viejo se dice: es lo que evita la discusión en la caja.
  const cortado = () => Date.now() - contesto > 60000;

  function cuando(r) {
    const d = r.dias && r.dias.length && r.dias.length < 7 ? r.dias.slice().sort().map((x) => dias()[x - 1]).join(", ") : "";
    return [d, r.desde && r.hasta ? llenar(t("de %1 a %2"), r.desde, r.hasta) : ""].filter(Boolean).join(" ");
  }
  function renglon(i) {
    const p = C.precio(i, BAEvento.ahora()), no = C.agotado(i, BAEvento.ahora());
    return h("li" + (no ? ".agotado" : "") + (i.destacado ? ".destacado" : ""),
      h("div", h("b", i.nombre), i.detalle && h("small", i.detalle)),
      h("div.valor", no ? t("Agotado") : [p.antes && h("s", p.antes), p.precio]));
  }
  /// Las listas con algo adentro; las de esta hora, primero.
  function ordenadas(e, d) {
    const r = C.reloj(BAEvento.ahora(), e.huso);
    return (d.listas || []).filter((l) => (l.items || []).some((i) => i.nombre))
      .map((l) => ({ l, va: C.vigente(l.horario, r) })).sort((a, b) => b.va - a.va).map((x) => x.l);
  }

  Oficio.pagina({
    avisosDelLocal: (e, d) => C.avisos(d, BAEvento.ahora()).map((a) => h("p" + (a.urgente ? ".urgente" : ""), a.texto)),
    corte: () => (cortado() ? h("p.corte", t("Sin conexión con el local. Confirmá los precios en la caja.")) : null),
    turno: (e, d) => (d.turno && d.turno.numero ? [h("b", d.turno.numero), h("span", t("Ahora atienden"), h("strong", d.turno.puesto))] : null),
    indice: (e, d) => { const l = ordenadas(e, d); return l.length > 2 ? l.map((x) => h("a", { href: "#l-" + x.id }, x.titulo)) : null; },
    listas: (e, d) => {
      const l = ordenadas(e, d);
      if (!l.length) return d.turno && d.turno.numero ? null : h("p.vacia", t("Todavía no hay nada cargado. Preguntá en el mostrador."));
      return l.map((x) => h("section", { id: "l-" + x.id },
        h("div.lista-cabeza", h("h2", x.titulo), x.horario && h("p", cuando(x.horario))),
        h("ul.renglones", x.items.filter((i) => i.nombre).map(renglon))));
    },
    fechas: ficha.proximos,
    enlaces: ficha.enlaces,
    lugar: ficha.lugar,
  });
  // vivo.js avisa solo cuando algo cambia: si el local sigue ahí se pregunta aparte.
  setInterval(async () => {
    if (!document.hidden) {
      try { if ((await fetch("/api/v1/evento", { cache: "no-store" })).ok) contesto = Date.now(); } catch (e) { /* sin red */ }
    }
    repintar();
  }, 15000);
  document.addEventListener("visibilitychange", () => { if (!document.hidden) contesto = Date.now(); });
})();
