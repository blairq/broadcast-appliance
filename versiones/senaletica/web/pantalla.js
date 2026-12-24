// La tele de OurSigns (pantalla.html). Pregunta por los datos, los guarda y dibuja la hoja que toca.
// Regla de oro: con algo guardado, nunca queda en negro ni con un cartel de error para el cliente.
(function () {
  "use strict";
  const C = window.Cartelera;
  const q = new URLSearchParams(location.search);
  const yo = q.get("p") || "";
  const GUARDADO = "cartelera:" + yo;
  const PREGUNTA_MS = 2000, POR_HOJA = 7, SEGUNDOS = 12;
  const $ = (id) => document.getElementById(id);
  const t = (s) => (window.BAi18n ? window.BAi18n.t(s) : s);
  const llenar = (s, v) => s.replace("%1", v);
  const el = (tag, clase, texto) => {
    const e = document.createElement(tag);
    if (clase) e.className = clase;
    if (texto !== undefined) e.textContent = texto;
    return e;
  };

  let estado = null;    // lo último que se supo: {nombre, huso, idioma, tema, datos}
  let desfase = 0;      // reloj del local − reloj del televisor (los televisores suelen estar corridos)
  let ultimaVez = 0;    // cuándo contestó el local por última vez
  let hoja = 0, hojaDesde = 0, firma = "", llamado = null;
  const ahora = () => Date.now() + desfase;

  function guardar() {
    try { localStorage.setItem(GUARDADO, JSON.stringify({ estado, desfase, ultimaVez })); } catch (e) { /* sin lugar: sigue con lo que tiene en memoria */ }
  }
  function recuperar() {
    try {
      const g = JSON.parse(localStorage.getItem(GUARDADO) || "null");
      if (g && g.estado) { estado = g.estado; desfase = g.desfase || 0; ultimaVez = g.ultimaVez || 0; }
    } catch (e) { /* nada guardado */ }
  }

  async function preguntar() {
    const corta = new AbortController();
    const reloj = setTimeout(() => corta.abort(), 8000);
    try {
      const r = await fetch("/api/v1/evento", { cache: "no-store", signal: corta.signal });
      const e = r.ok ? await r.json() : null;
      if (e) {
        ultimaVez = Date.now();
        if (e.ahoraMs) desfase = e.ahoraMs - Date.now();
        // Mientras el programa arranca contesta sin datos: vale lo guardado.
        if (e.activo && e.oficio && e.oficio.tipo === "cartelera") {
          const nuevo = { nombre: e.nombre || "", huso: e.huso || "", idioma: e.idioma || "", tema: e.tema || "", datos: e.oficio.datos };
          if (JSON.stringify(nuevo) !== JSON.stringify(estado)) {
            const otroIdioma = !estado || estado.idioma !== nuevo.idioma;
            estado = nuevo;
            guardar();
            if (otroIdioma) await idioma();
          }
        }
      }
    } catch (e) { /* sin red: sigue con lo guardado */ }
    clearTimeout(reloj);
    pintar();
    setTimeout(preguntar, PREGUNTA_MS);
  }
  async function idioma() {
    if (!window.BAi18n) return;
    try { await window.BAi18n.iniciar({ contexto: "web/evento", evento: estado ? estado.idioma : "", preferir: "evento" }); firma = ""; } catch (e) { /* queda en español */ }
  }

  // --- Las hojas -----------------------------------------------------------------------------
  function hojaDeLista(h, ms) {
    const f = document.createDocumentFragment();
    const cabeza = el("div", "cabeza");
    cabeza.append(el("h1", "", h.lista.titulo));
    if (h.de > 1) cabeza.append(el("span", "", h.n + " / " + h.de));
    const ul = el("ul", "renglones");
    for (const i of h.items) {
      const no = C.agotado(i, ms);
      const li = el("li", (i.destacado ? "destacado " : "") + (no ? "agotado" : ""));
      const prod = el("div", "producto");
      prod.append(el("b", "", i.nombre));
      if (i.detalle) prod.append(el("small", "", i.detalle));
      const valor = el("div", "valor"), p = C.precio(i, ms);
      if (no) valor.textContent = t("Agotado");
      else {
        if (p.antes) valor.append(el("s", "", p.antes));
        valor.append(el("b", "", p.precio));
      }
      li.append(prod, valor);
      ul.append(li);
    }
    f.append(cabeza, ul);
    return f;
  }
  function cartel(texto, abajo, urgente) {
    const c = el("div", "cartel" + (urgente ? " urgente" : "") + (texto.length > 110 ? " largo" : texto.length > 40 ? " mediano" : ""));
    c.append(el("b", "", texto));
    if (abajo) c.append(el("span", "", abajo));
    return c;
  }
  function hojaDeTurno(turno) {
    const caja = el("div", "turno"), l = el("div", "llamado");
    l.id = "llamado";
    l.append(el("span", "", t("Turno")), el("b", String(turno.numero).length > 4 ? "largo" : "", turno.numero), el("strong", "", turno.puesto || ""));
    caja.append(l);
    const antes = (turno.ultimos || []).filter((u) => u.numero !== turno.numero).slice(0, 4);
    if (antes.length) {
      const u = el("div", "ultimos");
      u.append(el("h2", "", t("Llamados antes")));
      for (const x of antes) { const p = el("p"); p.append(el("b", "", x.numero), el("span", "", x.puesto || "")); u.append(p); }
      caja.append(u);
    }
    return caja;
  }
  // Las fotos quedan en la memoria de la tele: sin red siguen pasando, y la que no se pudo bajar no deja un hueco.
  const bajadas = new Map();
  function fotos(p) {
    const salen = [];
    for (const archivo of p.fotos || []) {
      let i = bajadas.get(archivo);
      if (!i || (i.dataset.mal && Date.now() - i.dataset.mal > 60000)) {
        i = el("img", "foto");
        i.alt = "";
        i.onerror = () => { i.dataset.mal = Date.now(); };
        i.src = "/evento/" + encodeURIComponent(archivo);
        bajadas.set(archivo, i);
      }
      if (i.complete && i.naturalWidth) salen.push({ clave: "f" + archivo, arma: () => i, foto: true });
    }
    return salen;
  }
  /// Una hoja, una foto, una hoja…: el precio no queda esperando a que pasen todas las fotos.
  function intercalar(a, b) {
    const salen = [];
    for (let n = 0; n < Math.max(a.length, b.length); n++) salen.push(...a.slice(n, n + 1), ...b.slice(n, n + 1));
    return salen;
  }
  function hojaDeVivo(v) {
    if (v.tipo === "video") {
      const e = el("video", "marco");
      e.src = v.url; e.autoplay = e.loop = e.muted = true;
      e.setAttribute("playsinline", "");
      return e;
    }
    const e = el("iframe", "marco");
    e.src = v.url;
    e.allow = "autoplay; encrypted-media";
    e.referrerPolicy = "strict-origin-when-cross-origin"; // sin esto YouTube no deja verlo
    return e;
  }

  /// Todo lo que va rotando en esta tele, ahora: [{clave, arma()}]. Nunca vacío.
  function loQueToca(ms) {
    const d = estado.datos, r = C.reloj(ms, estado.huso), p = C.pantalla(d, yo);
    if (!p) return [{ clave: "sin", arma: () => cartel(estado.nombre || t("Pantalla"), t("Esta pantalla ya no está en la lista. Elegí otra en el programa.")) }];
    const avisos = C.avisos(d, ms);
    const deAvisos = (lista) => lista.map((a) => ({ clave: "a" + JSON.stringify(a), arma: () => cartel(a.texto, "", a.urgente) }));
    if (p.muestra === "vivo") {
      const v = C.vivo(p.vivo);
      if (v && navigator.onLine !== false) return [{ clave: "v" + v.url, arma: () => hojaDeVivo(v), vivo: true }];
    }
    if (p.muestra === "turnos") {
      if (d.turno && d.turno.numero) return [{ clave: "t" + JSON.stringify([d.turno.numero, d.turno.puesto, d.turno.ultimos]), arma: () => hojaDeTurno(d.turno) }];
      const espera = deAvisos(avisos);
      return espera.length ? espera : [{ clave: "te", arma: () => cartel(estado.nombre || "", t("Enseguida llamamos el próximo turno")) }];
    }
    const listas = C.listasDe(d, p), ahoraVan = p.muestra === "avisos" ? [] : listas.filter((l) => C.vigente(l.horario, r));
    const hojas = C.hojas(ahoraVan, POR_HOJA).map((h) => ({
      clave: "l" + h.n + JSON.stringify([h.lista.titulo, h.de, h.items.map((i) => [i.nombre, i.detalle, C.precio(i, ms), C.agotado(i, ms), i.destacado])]),
      arma: () => hojaDeLista(h, ms),
    }));
    // Con listas, los avisos comunes van abajo; los urgentes, a pantalla entera entre hoja y hoja.
    if (hojas.length) return intercalar(hojas, fotos(p)).concat(deAvisos(avisos.filter((a) => a.urgente)));
    if (p.muestra === "avisos" && (avisos.length || fotos(p).length)) return intercalar(deAvisos(avisos), fotos(p));
    // Fuera de hora no queda en negro: el nombre del local y cuándo vuelve.
    const px = C.proxima(listas, r);
    const dias = [t("lunes"), t("martes"), t("miércoles"), t("jueves"), t("viernes"), t("sábado"), t("domingo")];
    const cuando = !px ? "" : px.hoy ? llenar(t("Hoy, desde las %1"), px.desde) : llenar(t("Desde las %1"), px.desde) + ", " + dias[px.dia - 1];
    return [{ clave: "c" + cuando, arma: () => cartel(estado.nombre || t("Pantalla"), cuando) }].concat(deAvisos(avisos));
  }

  function pintar() {
    const ms = ahora();
    // El corte se cuenta a los 20 s: un tropiezo de la red no se muestra.
    const sin = Date.now() - ultimaVez > 20000;
    $("corte").hidden = !sin;
    if (!estado) {
      if (firma !== "nada") { firma = "nada"; $("hoja").replaceChildren(cartel(t("Conectando con el local…"))); }
      return;
    }
    if (estado.tema) document.documentElement.dataset.tema = estado.tema;
    const huso = estado.huso || undefined;
    const hhmm = (x) => { try { return new Date(x).toLocaleTimeString("es-AR", { hour: "2-digit", minute: "2-digit", hourCycle: "h23", timeZone: huso }); } catch (e) { return new Date(x).toTimeString().slice(0, 5); } };
    if (sin) $("corte").textContent = llenar(t("Sin conexión desde las %1"), hhmm(ultimaVez + desfase));
    $("hora").textContent = hhmm(ms);

    const van = loQueToca(ms), p = C.pantalla(estado.datos, yo);
    const seg = (p && p.segundos) || SEGUNDOS;
    if (!hojaDesde) hojaDesde = ms;
    if (ms - hojaDesde > seg * 1000 || ms < hojaDesde) { hoja++; hojaDesde = ms; }
    const h = van[hoja % van.length];
    $("pie").hidden = !!h.vivo;
    const comunes = h.clave[0] === "a" || h.clave[0] === "c" ? [] : C.avisos(estado.datos, ms).filter((a) => !a.urgente || h.clave[0] === "t");
    $("aviso").textContent = comunes.length ? comunes[Math.floor(ms / 1000 / seg) % comunes.length].texto : "";
    if (h.clave !== firma) {
      firma = h.clave;
      const m = $("hoja");
      m.replaceChildren(h.arma());
      m.classList.remove("entra");
      void m.offsetWidth; // vuelve a empezar la entrada
      m.classList.add("entra");
    }
    turnoNuevo(p);
  }

  // --- El llamado -----------------------------------------------------------------------------
  let audio = null;
  function preparaSonido() {
    const A = window.AudioContext || window.webkitAudioContext;
    if (!A) return;
    if (!audio) audio = new A();
    const ver = () => { $("sonido").hidden = audio.state === "running"; };
    audio.onstatechange = ver;
    if (audio.state !== "running") audio.resume().then(ver, ver);
    setTimeout(ver, 500);
  }
  function timbre() {
    if (!audio || audio.state !== "running") return;
    [[659, 0], [523, 0.45]].forEach(([hz, en]) => { // dos notas que bajan: un timbre de sala, no una alarma
      const o = audio.createOscillator(), g = audio.createGain(), i = audio.currentTime + en;
      o.frequency.value = hz;
      g.gain.setValueAtTime(0.0001, i);
      g.gain.exponentialRampToValueAtTime(0.5, i + 0.02);
      g.gain.exponentialRampToValueAtTime(0.0001, i + 0.9);
      o.connect(g); g.connect(audio.destination);
      o.start(i); o.stop(i + 1);
    });
  }
  function turnoNuevo(p) {
    if (!p || p.muestra !== "turnos") return;
    if (audio === null) preparaSonido();
    const x = estado.datos.turno, clave = x && x.numero ? x.numero + "|" + x.puesto + "|" + (x.llamadoMs || 0) : "";
    if (llamado === null) { llamado = clave; return; } // al prender la tele no se vuelve a llamar al último
    if (clave === llamado) return;
    llamado = clave;
    if (!clave) return;
    timbre();
    const l = $("llamado");
    if (l) { l.classList.remove("suena"); void l.offsetWidth; l.classList.add("suena"); }
    if (p.voz && window.speechSynthesis) {
      const v = new SpeechSynthesisUtterance(t("Turno") + " " + String(x.numero).split("").join(" ") + ". " + (x.puesto || ""));
      v.lang = estado.idioma || "es-AR"; v.rate = 0.9;
      setTimeout(() => speechSynthesis.speak(v), 1300);
    }
  }
  const activa = () => { if (audio) audio.resume(); };
  addEventListener("click", activa);
  addEventListener("keydown", activa);

  recuperar();
  (estado ? idioma() : Promise.resolve()).then(() => { pintar(); preguntar(); });
  setInterval(pintar, 1000);
  // Le avisa al programa que está viva y qué muestra: si se apaga, el programa lo dice.
  if (window.BACanal) {
    window.BACanal.abrir({
      tipo: "pantalla",
      idClave: "cartelera-" + yo,
      extra: { p: yo },
      que: () => {
        const p = estado && C.pantalla(estado.datos, yo);
        return (p && p.nombre) || yo || "OurSigns";
      },
      onMostrar: (url) => { location.href = url; },
    });
  }
  // La tele no se tiene que dormir (donde el navegador lo permite).
  if (navigator.wakeLock) navigator.wakeLock.request("screen").catch(() => {});
})();
