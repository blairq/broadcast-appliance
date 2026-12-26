// La votación proyectada. Consulta al gateway y dibuja lo que le manda.
(async () => {
  "use strict";
  // Los textos, en el idioma del evento.
  await BAi18n.iniciar({ contexto: "web/pantalla", preferir: "evento" });
  const q = new URLSearchParams(location.search);
  const clave = q.get("k") || "";
  // La dirección que va adentro del QR: la arma quien manda a mostrar esto,
  // porque es el único que sabe con qué IP lo van a alcanzar los teléfonos.
  const entrada = q.get("entrada") || "";

  if (entrada) $("qr").src = "../qr.svg?texto=" + encodeURIComponent(entrada);
  else $("como").classList.add("oculto");

  let ultimo = "";

  function pintar(v) {
    const hay = v && v.hay === true;
    $("hay").classList.toggle("hidden", !hay);
    $("nada").classList.toggle("hidden", hay);
    if (!hay) { document.title = t("Votación"); return; }

    $("estado").textContent = [v.modo === "formal" ? t("Votación") : t("Encuesta"),
                               v.abierta ? t("abierta") : t("cerrada"),
                               v.vinculante ? "" : t("consulta, no vinculante")].filter(Boolean).join(" · ");
    $("estado").className = "estado" + (v.abierta ? " abierta" : "");
    // textContent y nunca innerHTML: la pregunta la escribió una persona.
    $("pregunta").textContent = v.pregunta || "";
    document.title = v.pregunta || t("Votación");

    // `resultado` viene SOLO cuando el gateway considera que corresponde. Sin
    // él se muestran las opciones sin números: la gente tiene que saber qué
    // está votando aunque todavía no pueda ver cómo va.
    const res = v.repartoReservado ? null : v.resultado || null;
    // Por coeficiente decide el peso: la barra va con él.
    const cuanto = (o) => (o.peso !== undefined ? o.peso : o.votos || 0);
    const total = res ? res.reduce((a, o) => a + cuanto(o), 0) || 1 : 1;

    const cont = $("opciones");
    cont.textContent = "";
    (v.opciones || []).forEach((texto, i) => {
      const o = document.createElement("div");
      o.className = "op" + (res ? "" : " sinnumeros");
      const fila = document.createElement("div");
      fila.className = "fila";
      const n = document.createElement("span");
      n.className = "nombre";
      n.textContent = texto;
      const c = document.createElement("span");
      c.className = "n";
      c.textContent = !res ? "" : res[i].votos + (res[i].peso !== undefined ? " · " + (res[i].peso * 100 / (v.basePeso || v.podianPeso || 100)).toLocaleString(document.documentElement.lang || undefined, { maximumFractionDigits: 2 }) + " %" : "");
      fila.append(n, c);
      const riel = document.createElement("div");
      riel.className = "riel";
      const lleno = document.createElement("div");
      lleno.className = "lleno";
      lleno.style.width = res ? Math.round((cuanto(res[i]) / total) * 100) + "%" : "0";
      riel.appendChild(lleno);
      o.append(fila, riel);
      cont.appendChild(o);
    });

    if (res && res.some((x) => x.peso !== undefined) && v.base) {
      const nota = document.createElement("p");
      nota.className = "reservado";
      nota.textContent = v.base === "miembros" ? t("Porcentajes por coeficiente, sobre todo el cuerpo.") : t("Porcentajes por coeficiente, sobre los presentes.");
      cont.appendChild(nota);
    }
    if (v.pesoReservado || v.repartoReservado) {
      const nota = document.createElement("p");
      nota.className = "reservado";
      nota.textContent = v.repartoReservado
        ? t("Con tan pocos votos secretos no se muestra cuántos tuvo cada opción: se sabría quién votó qué.")
        : t("Se decide por coeficiente. Como el voto es secreto, no se muestra cuánto sumó cada opción: con eso se sabría quién votó qué.");
      cont.appendChild(nota);
    }

    // El quórum con sus dos números, que es como se lee desde la sala.
    const de = v.presentes || v.podian || 0; // en una formal, los que están o están representados
    $("cuenta").textContent = de > 0
      ? BAi18n.llenar(t("votaron %1 de %2"), v.votaron, de)
      : BAi18n.llenar(t("votaron %1"), v.votaron);
    // El QR no hace falta una vez cerrada: ya no se puede votar.
    $("como").classList.toggle("oculto", !entrada || !v.abierta);
  }

  // Se redibuja solo si cambió: en una pantalla proyectada, repintar hace parpadear las barras.
  function aplicar(v) {
    const firma = JSON.stringify(v);
    if (firma === ultimo) return;
    ultimo = firma;
    pintar(v);
  }

  // Una vez al abrir; lo demás llega por el canal de control (la sala avisa cada voto).
  // Si la red se corta, lo que está en pantalla se queda: borrarlo sería dejar la sala
  // sin saber qué se está votando.
  fetch("/api/votacion", { cache: "no-store", headers: { "X-BA-Clave": clave } })
    .then((r) => r.json())
    .then((j) => aplicar(j.votacion))
    .catch(() => {});

  window.BACanal.abrir({
    tipo: "pantalla",
    extra: { vista: "votacion" },
    idClave: "pantalla-votacion",
    que: () => "votacion",
    onMostrar: (url) => { location.href = url; },
    onAviso: (m) => { if (m.type === "votacion") aplicar(m.votacion); },
  });
})();
