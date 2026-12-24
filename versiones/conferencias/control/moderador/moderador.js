/* /control/moderador/: una sala del congreso, desde el teléfono de quien cuida el tiempo. La agenda la
   tiene la app (oficio/Agenda.cpp): acá se muestra y se piden las mismas acciones que en la ventana. */
(() => {
  "use strict";
  const C = BA.control, PREGUNTA_MS = 2500, SEGURO_MS = 5000, REBOTE_MS = 500;
  const llenar = (s, ...v) => BAi18n.llenar(s, ...v);
  const guardada = () => { try { return localStorage.getItem("moderador-sala"); } catch (_) { return null; } };
  let agenda = null, desfase = 0, sala = guardada(), ocupado = false, turno = 0, firma = "", seguro = { que: "", hasta: 0 };

  const ahora = () => Date.now() + desfase;
  const salas = () => [...new Set((agenda.charlas || []).map((c) => c.sala || ""))];
  const fila = () => (agenda.porSala || {})[sala] || null;
  const cuenta = (ms) => {
    const s = Math.ceil(Math.abs(ms) / 1000), dos = (n) => String(n).padStart(2, "0");
    return (ms < 0 ? "+" : "") + (s >= 3600 ? Math.floor(s / 3600) + ":" + dos(Math.floor((s % 3600) / 60)) : Math.floor(s / 60)) + ":" + dos(s % 60);
  };
  function nota(texto) { $("nota").textContent = texto; $("nota").hidden = !texto; }

  async function traer() {
    clearTimeout(turno);
    try {
      const r = await C.llamar("oficio", { accion: "ver" });
      const v = (r && r.vista) || r || {};
      agenda = v.privado || {};
      nota("");
      pintar();
    } catch (e) { nota(e.message); }
    turno = setTimeout(() => { if (!document.hidden) traer(); }, PREGUNTA_MS);
  }
  async function pedir(accion, datos) {
    if (ocupado) return;
    ocupado = true;
    try { await C.hacer("oficio", { accion, datos }); } catch (_) { /* el aviso ya salió */ } finally { ocupado = false; seguro.que = ""; await traer(); }
  }
  const boton = (texto, tocar, clase) => {
    const b = el("button", clase || "", texto);
    b.type = "button";
    b.addEventListener("click", tocar);
    return b;
  };
  /// Lo que no conviene tocar sin querer se toca dos veces: la primera pregunta en el mismo botón.
  function conSeguro(que, texto, pregunta, hacer, clase) {
    const armado = seguro.que === que && seguro.hasta > Date.now();
    return boton(armado ? pregunta : texto, () => {
      if (armado) return Date.now() > seguro.hasta - SEGURO_MS + REBOTE_MS ? hacer() : undefined; // un doble toque no confirma
      seguro = { que, hasta: Date.now() + SEGURO_MS };
      pintar();
      setTimeout(pintar, SEGURO_MS + 50);
    }, clase);
  }

  function lasSalas(todas) {
    $("salas").hidden = todas.length < 2;
    $("salas").replaceChildren(...todas.map((s) => {
      const b = boton(s || t("Sin sala"), () => { sala = s; try { localStorage.setItem("moderador-sala", s); } catch (_) { /* privado */ } pintar(); });
      b.setAttribute("aria-pressed", String(s === sala));
      return b;
    }));
    $("sala").textContent = sala || t("La sala");
  }
  function laDeAhora(f, charlas) {
    const c = charlas.find((x) => x.id === f.actual), sigue = charlas.find((x) => x.id === f.sigue), caja = el("div", "actual"), botones = el("div", "botones");
    if (c) {
      caja.append(el("strong", "", c.titulo));
      if (c.quien) caja.append(el("p", "", c.quien));
      const reloj = el("div", "cuenta");
      reloj.id = "cuenta";
      caja.append(reloj, el("p", "", llenar(t("Termina a las %1"), new Date(c.terminaMs).toLocaleTimeString([], { hour: "2-digit", minute: "2-digit", hour12: false }))));
      botones.append(conSeguro("terminar " + c.id, c.tipo === "pausa" ? t("Terminar la pausa") : t("Terminar la charla"), t("¿Seguro? Tocá otra vez"), () => pedir("terminar", { id: c.id }), "principal"),
        boton(t("−5 min"), () => pedir("sumar", { id: c.id, minutos: -5 })), boton(t("+5 min"), () => pedir("sumar", { id: c.id, minutos: 5 })),
        // A una que lleva rato se le pregunta: vuelve a empezar de cero, con su reloj y su video.
        ahora() - c.inicioMs >= 2 * 60000
          ? conSeguro("volver " + c.id, t("Tocada por error"), t("Se pierde su comienzo. Tocá otra vez"), () => pedir("volver", { id: c.id, seguro: true }))
          : boton(t("Tocada por error"), () => pedir("volver", { id: c.id })));
    } else if (sigue) {
      caja.append(el("p", "", llenar(t("Sigue a las %1"), sigue.horaEstimada)), el("strong", "", sigue.titulo));
      if (sigue.quien) caja.append(el("p", "", sigue.quien + (sigue.llego ? ", " + t("ya llegó") : "")));
      const empezar = () => pedir("empezar", { id: sigue.id });
      const texto = sigue.tipo === "pausa" ? t("Empezar la pausa") : t("Empezar la charla");
      botones.append(sigue.inicioMs - ahora() > 15 * 60000 ? conSeguro("empezar " + sigue.id, texto, t("Falta un rato. Tocá otra vez"), empezar, "principal") : boton(texto, empezar, "principal"));
      const hechas = charlas.filter((x) => x.estado === "hecho" && ahora() - x.terminoMs < 10 * 60000).sort((a, b) => b.terminoMs - a.terminoMs);
      if (hechas[0]) botones.append(boton(t("Volver a la anterior"), () => pedir("volver", { id: hechas[0].id })));
    }
    if (botones.children.length) caja.append(botones);
    $("ahora").replaceChildren(caja);
    // El mensaje sale en el reloj del orador de esta sala.
    $("aviso").hidden = !c || c.tipo === "pausa";
    const puesto = (agenda.avisos || {})[sala] || "";
    $("frases").replaceChildren(...[t("Más cerca del micrófono"), t("Más despacio"), t("Pasemos a las preguntas"), t("Hay que cerrar")].map((x) => boton(x, () => pedir("avisar", { sala, texto: x }))));
    $("puesto").hidden = !puesto;
    $("puesto").replaceChildren(llenar(t("En su reloj dice: %1"), puesto) + " ", boton(t("Sacarlo"), () => pedir("avisar", { sala, texto: "" })));
    return c;
  }
  function pintar() {
    if (agenda === null) return;
    const todas = salas();
    if (!todas.length) { nota(t("Todavía no hay programa.")); return; }
    if (!todas.includes(sala)) sala = todas[0];
    const f = fila();
    // Con un botón a medio confirmar, o sin nada nuevo, no se vuelve a dibujar.
    const nueva = JSON.stringify([sala, seguro.que && seguro.hasta > Date.now(), f, agenda.avisos, agenda.charlas]);
    if (nueva === firma) return;
    firma = nueva;
    lasSalas(todas);
    if (!f) {
      $("ahora").replaceChildren(el("p", "", t("No queda nada en esta sala.")));
      $("aviso").hidden = $("despues").hidden = true;
      return;
    }
    const charlas = agenda.charlas.filter((c) => (c.sala || "") === sala && c.dia === f.dia);
    const actual = laDeAhora(f, charlas);
    const quedan = charlas.filter((c) => c.estado === "pendiente" && (actual || c.id !== f.sigue));
    $("despues").hidden = quedan.length === 0;
    $("lista").replaceChildren(...quedan.map((c) => {
      const li = el("li"), quien = el("div", "quien");
      quien.append(el("strong", "", c.titulo), el("span", "", [c.horaEstimada, c.quien].filter(Boolean).join(", ")));
      li.append(quien, conSeguro("empezar " + c.id, t("Empezar"), t("Tocá otra vez"), () => pedir("empezar", { id: c.id })));
      return li;
    }));
    reloj();
  }
  function reloj() {
    const caja = $("cuenta"), f = agenda && fila(), c = f && (agenda.charlas || []).find((x) => x.id === f.actual);
    if (!caja || !c) return;
    const queda = c.terminaMs - ahora();
    caja.textContent = cuenta(queda);
    caja.className = "cuenta" + (queda < 0 ? " pasado" : queda < 5 * 60000 ? " poco" : "");
  }

  $("escribir").addEventListener("submit", (e) => {
    e.preventDefault();
    const texto = $("texto").value.trim();
    if (texto) pedir("avisar", { sala, texto }).then(() => { $("texto").value = ""; });
  });
  document.addEventListener("visibilitychange", () => { if (!document.hidden && agenda !== null) traer(); });
  setInterval(reloj, 500);

  // Los colores del tema que eligió el evento, y la hora del programa: el teléfono puede estar corrido.
  fetch("/api/v1/evento").then((r) => r.json()).then((e) => {
    if (e.tema) document.documentElement.dataset.tema = e.tema;
    if (e.ahoraMs) desfase = e.ahoraMs - Date.now();
  }).catch(() => {});

  BA.conexion.arrancar({
    alListo() {
      if (C.puede("oficio")) return traer();
      BA.conexion.mensaje(t("Este teléfono no puede ver la agenda"),
                          t("Ya estaba emparejado para otra cosa. Olvidalo acá y volvé a leer el código de «Reloj del orador»."), true);
    },
  });
})();
