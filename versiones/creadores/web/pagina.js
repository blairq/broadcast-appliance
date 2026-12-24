// La página de OurShow: el vivo, de qué se habla, lo mejor de la noche y cuándo es el próximo.
// Los datos son los del programa (e.oficio, tipo «programa»): temas, momentos publicados y meta.
"use strict";
(function () {
  const { h, t, llenar, dia, mayuscula, hoy, ficha, alCalendario, reloj, compartir } = Oficio;
  const limpio = (s) => String(s || "").replace(/[‹›]/g, "");
  const PLATAFORMA = { youtube: "YouTube", twitch: "Twitch", facebook: "Facebook" };
  const enVivo = (e) => e.estado === "en_vivo" || e.estado === "pausa";

  /// 4325 → «1:12:05», como lo escribe YouTube.
  function minuto(seg) {
    const s = Math.max(0, Math.floor(seg)), dos = (n) => String(n).padStart(2, "0");
    return (s >= 3600 ? Math.floor(s / 3600) + ":" + dos(Math.floor(s / 60) % 60) : String(Math.floor(s / 60))) + ":" + dos(s % 60);
  }

  /// El enlace al video en ese segundo; "" si no hay cómo entrar ahí. Va el segundo del vivo y no el de
  /// la grabación: el video que queda en YouTube es el vivo mismo.
  const enElVideo = (e, seg) => (Oficio.enElMinuto(e, { vivoSeg: seg }) || {}).url || "";

  // --- Cómo está: lo primero que quiere saber quien entra ----------------------------------------
  function estado(e) {
    if (e.estado === "pausa") return h("span.estado", t("En pausa, ya volvemos"));
    if (enVivo(e)) return h("span.estado.en_vivo", t("En vivo ahora"));
    if (e.estado === "terminado") return h("span.estado", e.fecha ? llenar(t("Fue el %1"), dia(e.fecha)) : t("Ya terminó"));
    return null;
  }

  // --- Antes de empezar: cuánto falta y de qué va ----------------------------------------------
  function espera(e, d) {
    if (enVivo(e) || e.estado === "terminado") return null;
    const falta = (e.inicioMs || 0) - BAEvento.ahora();
    const temas = (d.temas || []).map((x) => limpio(x.titulo)).filter(Boolean);
    const hora = e.inicioMs ? new Intl.DateTimeFormat(Oficio.idioma(), { hour: "2-digit", minute: "2-digit", timeZoneName: "short", hourCycle: /^es/.test(Oficio.idioma()) ? "h23" : undefined }).format(new Date(e.inicioMs)) : "";
    const cuando = [e.fecha && (e.fecha === hoy(e) ? t("Hoy") : mayuscula(dia(e.fecha))), hora].filter(Boolean).join(", ");
    if (!cuando && !temas.length) return h("p.bajada", limpio(e.bajada) || t("Acá vas a ver el vivo, los temas de la noche y los mejores momentos."));
    return [
      falta > 0 ? h("p.cuanto", h("span", t("Empezamos en")), reloj(e.inicioMs, t("Ya casi"))) : e.inicioMs ? h("p.cuanto", h("span", t("Estamos por empezar")), h("span.num", t("Ya casi"))) : null,
      cuando && h("p.cuando", cuando),
      limpio(e.bajada) && h("p.bajada", limpio(e.bajada)),
      temas.length ? h("ul.de-que-va", { "aria-label": t("De qué va") }, temas.map((x) => h("li", x))) : null,
      falta > 0 ? alCalendario(e, { titulo: limpio(e.nombre), dia: e.fecha, hora: horaDe(e), minutos: 120, detalle: limpio(e.bajada) }, t("Avisame en el calendario")) : null,
    ];
  }
  /// «HH:MM» en el huso del evento, que es como lo espera el calendario.
  function horaDe(e) {
    try { return new Intl.DateTimeFormat("en-GB", { hour: "2-digit", minute: "2-digit", hourCycle: "h23", timeZone: e.huso || undefined }).format(new Date(e.inicioMs)); }
    catch (err) { return ""; }
  }

  // --- Al lado del video ----------------------------------------------------------------------
  function ahora(e, d) {
    if (!enVivo(e)) return null;
    // La misma cuenta regresiva de la escena de espera: el vivo ya está abierto y el programa todavía no empezó.
    // En el video llega a cero más tarde que en la sala.
    const cero = d.cuentaMs > 0 ? d.cuentaMs + (BAEvento.atraso ? BAEvento.atraso() : 0) : 0;
    if (cero > BAEvento.ahora()) return h("p.cuanto", h("span", t("Empezamos en")), reloj(cero, t("Ya casi")));
    const l = d.temas || [], i = l.findIndex((x) => x.estado === "actual"), sigue = l.slice(i + 1).find((x) => x.estado === "pendiente");
    if (i < 0 && !sigue) return null;
    return [
      i >= 0 && [h("p.ceja", t("Ahora")), h("p.tema-ahora", limpio(l[i].titulo))],
      sigue && h("p.despues", h("span", t("Sigue") + " "), limpio(sigue.titulo)),
    ];
  }
  /// La votación o el sorteo del chat: lo mismo que está en la escena.
  function juego(e, d) {
    const j = d.juego;
    if (!enVivo(e) || !j || !j.titulo) return null;
    // Cierra en la sala: a quien mira el video le queda menos (BAEvento.atraso).
    const hasta = j.hastaMs - (BAEvento.atraso ? BAEvento.atraso() : 0);
    const abierto = j.estado === "abierto", falta = abierto && hasta > BAEvento.ahora();
    const cierra = falta && h("p.queda", t("Cierra en") + " ", reloj(hasta, "0:00"));
    if (j.tipo === "sorteo") return [
      h("p.ceja", t("Sorteo")), h("p.meta-titulo", limpio(j.titulo)),
      j.ganador ? [h("p.tema-ahora", limpio(j.ganador)), h("p.nota", [PLATAFORMA[j.fuente], llenar(t("Ganó entre %1 anotados"), j.total)].filter(Boolean).join(" · "))]
        : abierto ? [h("p.nota", t("Para participar, escribí en el chat:")), h("p.tema-ahora", limpio(j.palabra)), h("p.nota", llenar(t("Anotados: %1"), j.total)), cierra]
        : h("p.nota", llenar(t("Anotados: %1"), j.total) + ". " + t("Ya no se anota nadie más.")),
    ];
    return [
      h("p.ceja", abierto ? t("Votación abierta") : j.empate ? t("Empataron") : t("Así votaron")), h("p.meta-titulo", limpio(j.titulo)),
      h("ol.votos", (j.opciones || []).map((o) => h("li" + (!abierto && o.gana ? ".gana" : ""),
        h("span.barra-voto", { estilo: { width: o.parte + "%" }, "aria-hidden": "true" }), h("span.que", limpio(o.titulo)), h("b.num", o.parte + "%")))),
      h("p.nota", abierto ? t("Votá escribiendo el número en el chat del video.") : llenar(t("Votos: %1"), j.total)), cierra,
    ];
  }
  function meta(e, d) {
    const m = d.meta;
    if (!m || !m.titulo) return null;
    const van = m.van || 0, hasta = Math.max(1, m.objetivo || 1), parte = Math.min(100, Math.round((100 * van) / hasta));
    return [
      h("p.meta-titulo", limpio(m.titulo)),
      h("p.meta-cuenta", h("b.num", String(van)), " " + llenar(t("de %1"), hasta)),
      h("div.barra", { role: "progressbar", "aria-valuemin": 0, "aria-valuemax": hasta, "aria-valuenow": Math.min(van, hasta), "aria-label": limpio(m.titulo) },
        h("span", { estilo: { width: parte + "%" } })),
      van >= hasta && h("p.llegamos", t("¡Llegamos!")),
    ];
  }

  // --- A quién se le agradece: los nombres, si quien conduce eligió mostrarlos -------------------------
  function gracias(e, d) {
    if (!enVivo(e) && e.estado !== "terminado") return null;
    const l = [...new Set((d.gracias || []).map((x) => limpio(x.nombre)).filter(Boolean))].reverse();
    return l.length ? h("ul.nombres", l.slice(0, 40).map((x) => h("li", x))) : null;
  }

  // --- Lo mejor de la noche: los momentos que eligió quien conduce --------------------------------
  // Antes de empezar no van: los que quedaron son de la noche anterior, que tiene otro video.
  function mejor(e, d) {
    if (!enVivo(e) && e.estado !== "terminado") return null;
    const l = (d.momentos || []).filter((x) => limpio(x.titulo)).slice().sort((a, b) => a.vivoSeg - b.vivoSeg);
    return l.length ? h("ul.momentos", l.map((x) => {
      const u = enElVideo(e, x.vivoSeg);
      return h("li", h(u ? "a" : "div", { href: u }, x.vivoSeg >= 0 && h("span.num", minuto(x.vivoSeg)), h("b", limpio(x.titulo)), u && h("small", t("Ver desde acá"))));
    })) : null;
  }

  // --- La noche entera: los temas en orden, cada uno entra al video en su minuto -------------------
  function noche(e, d) {
    if (!enVivo(e) && e.estado !== "terminado") return null;
    const l = (d.temas || []).filter((x) => limpio(x.titulo));
    if (!l.length || !l.some((x) => x.estado !== "pendiente")) return null;
    return [h("h2", enVivo(e) ? t("Llegaste tarde: mirá por dónde vamos") : t("De qué hablamos")),
      h("ol.temas", l.map((x) => {
        const u = enElVideo(e, x.vivoSeg), va = x.estado === "actual" && enVivo(e);
        if (x.estado === "pendiente" && !enVivo(e)) return null;
        return h("li" + (va ? ".va" : x.estado === "pendiente" ? ".falta" : ""), va ? { "aria-current": "true" } : {},
          h("span.num", x.estado !== "pendiente" && x.vivoSeg >= 0 ? minuto(x.vivoSeg) : ""), h(u ? "a" : "span", { href: u }, limpio(x.titulo)),
          va && h("small", t("Ahora")));
      }))];
  }

  Oficio.pagina({
    estado, espera, ahora, juego, meta, mejor, noche, gracias,
    proximos: ficha.proximos, avisos: ficha.avisos, anteriores: ficha.anteriores, enlaces: ficha.enlaces,
    colaborar: ficha.colaborar, auspiciantes: ficha.auspiciantes,
    compartir: (e) => compartir(e, enVivo(e) ? llenar(t("Estoy mirando %1"), limpio(e.nombre)) : limpio(e.nombre)),
  }, () => {
    // Sin video ni nada al lado, la franja no deja un hueco.
    const caja = document.querySelector(".mirar");
    caja.hidden = !caja.querySelector("section:not([hidden])");
    caja.classList.toggle("sin-video", document.getElementById("vivo").hidden);
  });
})();
