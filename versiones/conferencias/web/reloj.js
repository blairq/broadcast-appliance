// El reloj del orador. Lee la agenda de la sala (/api/v1/evento → oficio) y cuenta solo entre
// lectura y lectura: si se corta la red, el tiempo sigue bien y se avisa que puede no estar al día.
"use strict";
(function () {
  const $ = (id) => document.getElementById(id);
  const t = (s) => (window.BAi18n ? window.BAi18n.t(s) : s);
  const llenar = (s, ...v) => s.replace(/%([1-9])/g, (m, k) => (k - 1 < v.length ? String(v[k - 1]) : m));
  const limpio = (s) => String(s || "").replace(/[‹›]/g, "");
  const AVISO = 5 * 60000; // los últimos cinco minutos de exposición
  const pedida = new URLSearchParams(location.search).get("sala");
  let estado = null, desfase = 0, leido = Date.now(), idioma = null, sinClave = false;
  // Con la página privada, la agenda viene aparte y con la clave del enlace (#k=…), como en la página.
  const clave = ((/[#&]k=([0-9a-f]+)/i.exec(location.hash) || [])[1]) || "";
  async function conReservado(e) {
    sinClave = false;
    if (!e || !(e.privada || e.conClave)) return e;
    if (!clave) { sinClave = true; return e; }
    const r = await fetch("/api/v1/evento/reservado", { cache: "no-store", headers: { "X-BA-Pagina": clave } });
    if (r.status === 403) { sinClave = true; return e; }
    if (!r.ok) throw new Error(String(r.status)); // se reintenta: queda lo que se veía
    return Object.assign({}, e, await r.json());
  }

  function cuenta(ms) {
    const s = Math.ceil(Math.abs(ms) / 1000), dos = (n) => String(n).padStart(2, "0");
    return s >= 3600 ? Math.floor(s / 3600) + ":" + dos(Math.floor((s % 3600) / 60)) + ":" + dos(s % 60) : Math.floor(s / 60) + ":" + dos(s % 60);
  }
  function poner(id, texto) { if ($(id).textContent !== texto) $(id).textContent = texto; }

  async function leer() {
    try {
      const r = await fetch("/api/v1/evento", { cache: "no-store" });
      if (!r.ok) throw new Error(String(r.status));
      const e = await conReservado(await r.json());
      desfase = (e.ahoraMs || Date.now()) - Date.now();
      leido = Date.now();
      estado = e;
      if (e.idioma !== idioma && window.BAi18n) {
        idioma = e.idioma;
        await window.BAi18n.iniciar({ contexto: "web/evento", evento: idioma || "", preferir: "evento" });
        document.title = t("Reloj del orador");
      }
    } catch (err) { /* se avisa abajo cuando pasan 15 segundos */ }
    setTimeout(leer, 2000);
  }

  function pintar() {
    $("corte").hidden = Date.now() - leido < 15000;
    poner("corte", t("Sin conexión con la sala. El tiempo sigue, pero puede haber cambiado."));
    if (!estado) return;
    const d = (estado.oficio && estado.oficio.datos) || {}, todas = d.charlas || [];
    const salas = [...new Set(todas.map((c) => c.sala))].filter(Boolean);
    const elegir = pedida === null && salas.length > 1;
    if ($("salas").hidden === elegir) {
      $("salas").hidden = !elegir;
      $("salas").replaceChildren(...(elegir ? salas : []).map((s) => {
        const a = document.createElement("a");
        a.href = "?sala=" + encodeURIComponent(s); a.textContent = limpio(s);
        return a;
      }));
    }
    const sala = pedida !== null ? pedida : salas[0] || "";
    const ahora = Date.now() + desfase;
    const propias = todas.filter((c) => (c.sala || "") === sala || (!pedida && !c.sala));
    const ids = d.actuales || (d.actual ? [d.actual] : []);
    const c = propias.find((x) => ids.includes(x.id));
    const prox = propias.find((x) => x.estado === "pendiente" && (x.finMs || 0) > ahora);
    let fase = "espera", titulo = "", tiempo = "", que = "";
    if (c) {
      const queda = c.terminaMs - ahora, exponer = c.preguntasMs ? c.preguntasMs - ahora : queda;
      if (queda <= 0) { fase = "excedido"; titulo = t("Te pasaste"); tiempo = "+" + cuenta(queda); }
      else if (c.preguntasMs && exponer <= 0) { fase = "preguntas"; titulo = t("Preguntas"); tiempo = cuenta(queda); }
      else if (exponer <= AVISO) { fase = "aviso"; titulo = c.preguntasMs ? t("Andá cerrando: vienen las preguntas") : t("Andá cerrando"); tiempo = cuenta(exponer); }
      else { fase = "habla"; titulo = c.preguntasMs ? t("Hasta las preguntas") : t("Te quedan"); tiempo = cuenta(exponer); }
      que = [limpio(c.titulo), limpio(c.quien)].filter(Boolean).join(". ");
    } else if (prox) {
      const falta = prox.inicioMs - ahora;
      titulo = falta > 0 ? t("Empieza en") : t("Ya es la hora");
      tiempo = falta > 86400000 ? "–" : falta > 0 ? cuenta(falta) : "0:00";
      que = [limpio(prox.titulo), limpio(prox.quien)].filter(Boolean).join(". ");
    } else if (sinClave) {
      titulo = t("Este reloj necesita el enlace completo: volvé a leer el QR del programa.");
    } else {
      titulo = todas.length ? t("No hay más charlas en esta sala.") : t("Todavía no hay programa.");
    }
    document.body.dataset.fase = fase;
    poner("arriba", limpio(sala));
    poner("fase", titulo);
    poner("tiempo", tiempo);
    $("tiempo").className = tiempo.length > 5 ? "largo" : "";
    poner("charla", que);
    // Un mensaje de la mesa tapa el nombre de la charla: quien habla ya lo sabe.
    const aviso = limpio((d.avisos || {})[sala]);
    poner("aviso", aviso);
    $("aviso").hidden = !aviso; $("charla").hidden = !!aviso;
    poner("sigue", c && prox ? llenar(t("Sigue a las %1: %2"), prox.horaEstimada || prox.hora, limpio(prox.titulo)) : "");
  }

  // Que la tablet no se apague en medio de la charla (donde el navegador lo permite).
  const despierta = () => { if (navigator.wakeLock && document.visibilityState === "visible") navigator.wakeLock.request("screen").catch(() => {}); };
  document.addEventListener("visibilitychange", despierta);
  document.addEventListener("click", despierta);
  despierta();
  leer();
  setInterval(pintar, 250);
})();
