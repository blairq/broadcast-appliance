// La carta del cliente: los mismos datos y las mismas reglas que las teles (cartelera.js).
"use strict";
(function () {
  const { h, t, llenar, ficha, repintar } = Oficio;
  const C = window.Cartelera;
  const dias = () => [t("lun"), t("mar"), t("mié"), t("jue"), t("vie"), t("sáb"), t("dom")];
  let contesto = Date.now();
  // Un precio que puede estar viejo se dice: es lo que evita la discusión en la caja.
  const cortado = () => Date.now() - contesto > 60000;

  // De qué lugar es esta carta: el del enlace (&l=, lo pone el QR) o el primero que se vio en este teléfono. Si en la
  // computadora del local se abre otro lugar (otra sucursal, una plantilla para probar), la carta no pasa a mostrar los
  // precios de ese otro: sigue con lo último de este, y lo dice.
  const q = new URLSearchParams(location.search);
  const leer = (k) => { try { return localStorage.getItem(k) || ""; } catch (e) { return ""; } };
  const anotar = (k, v) => { try { localStorage.setItem(k, v); } catch (e) { /* privado: sigue sin guardar */ } };
  let mio = q.get("l") || leer("carta:lugar");
  let ajeno = false;
  function propio(d) {
    if (!d || !d.lugar) return d;
    if (!mio) { mio = d.lugar; anotar("carta:lugar", mio); }
    ajeno = d.lugar !== mio;
    if (!ajeno) { anotar("carta:" + mio, JSON.stringify(d)); return d; }
    try { return JSON.parse(leer("carta:" + mio) || "{}"); } catch (e) { return {}; }
  }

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
    // Cada caja toma los datos de este lugar (propio): «corte» va primero y decide si son los de ahora o los guardados.
    corte: (e, d) => {
      propio(d);
      if (ajeno) return h("p.corte", t("Esta carta no está al día. Confirmá los precios en la caja."));
      return cortado() ? h("p.corte", t("Sin conexión con el local. Confirmá los precios en la caja.")) : null;
    },
    avisosDelLocal: (e, d) => C.avisos(propio(d), BAEvento.ahora()).map((a) => h("p" + (a.urgente ? ".urgente" : ""), a.texto)),
    turno: (e, d) => { d = propio(d); return d.turno && d.turno.numero && !ajeno ? [h("b", d.turno.numero), h("span", t("Ahora atienden"), h("strong", d.turno.puesto))] : null; },
    indice: (e, d) => { const l = ordenadas(e, propio(d)); return l.length > 2 ? l.map((x) => h("a", { href: "#l-" + x.id }, x.titulo)) : null; },
    listas: (e, d) => {
      d = propio(d);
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
  // Al desbloquear el teléfono se pregunta enseguida: solo una respuesta del local saca la nota del corte.
  document.addEventListener("visibilitychange", async () => {
    if (document.hidden) return;
    try { if ((await fetch("/api/v1/evento", { cache: "no-store" })).ok) contesto = Date.now(); } catch (e) { /* sigue el corte */ }
    repintar();
  });
})();
