// La tele de OurSigns (pantalla.html). Pregunta por los datos, los guarda y dibuja la hoja que toca.
// Regla de oro: con algo guardado, nunca queda en negro ni con un cartel de error para el cliente.
(function () {
  "use strict";
  const C = window.Cartelera;
  const q = new URLSearchParams(location.search);
  const yo = q.get("p") || "";
  // &cartel=<lista>&hoja=1&de=2: esa lista quieta, con la letra más grande que entre, para guardarla como imagen
  // (plugin «cartel-emergencia»). Con &tema= se elige el tema.
  const cartelDe = q.get("cartel") || "";
  const deMuestra = q.get("prueba") === "1" || !!cartelDe; // una copia para mirarla en la computadora: no suena ni cuenta como la tele
  // La clave de la dirección que manda el programa: con ella llegan los precios programados, y la tele los cambia sola
  // aunque el programa esté cortado. Sin ella (cualquiera que abra la página) no se ven antes de hora.
  const clave = (/[#&]k=([0-9a-f]+)/i.exec(location.hash) || [])[1] || "";
  // &l=<lugar>: de qué lugar es esta tele. Una con la dirección de antes no lo sabe, y no se adivina: el primero que
  // contesta puede ser el otro. Muestra lo que haya abierto, y la ventana pide que se le diga («suelta»).
  const mio = q.get("l") || "";
  const GUARDADO = "cartelera:" + yo + (mio && ":" + mio);
  const PREGUNTA_MS = 2000, SEGUNDOS = 12, CORTE_MS = 20000, CORTE_LARGO_MS = 10 * 60000;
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
  let ajeno = false;    // el programa tiene abierto otro lugar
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
        if (e.ahoraMs) desfase = e.ahoraMs - Date.now();
        // Mientras el programa arranca contesta sin estos datos, y con otro lugar abierto, con los de ese otro: vale lo
        // guardado, y es un corte como cualquiera, porque un cambio de precio no llega.
        const esCartelera = e.activo && e.oficio && e.oficio.tipo === "cartelera";
        ajeno = !!esCartelera && !deMuestra && !!mio && e.oficio.datos.lugar !== mio;
        if (esCartelera && !ajeno) {
          if (e.parteConClave && clave) {
            const c = await fetch("/api/v1/evento/reservado", { cache: "no-store", signal: corta.signal, headers: { "X-BA-Pagina": clave } });
            if (c.ok) e.oficio = (await c.json()).oficio || e.oficio;
          }
          ultimaVez = Date.now();
          const nuevo = { nombre: e.nombre || "", huso: e.huso || "", idioma: e.idioma || "", tema: e.tema || "", datos: e.oficio.datos };
          if (JSON.stringify(nuevo) !== JSON.stringify(estado)) {
            const otroIdioma = !estado || estado.idioma !== nuevo.idioma;
            estado = nuevo;
            entran = 99;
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
    const ul = el("ul", "renglones " + h.letra);
    if (h.letra === "columnas" && !h.parada) ul.style.gridTemplateRows = "repeat(" + Math.ceil(h.items.length / 2) + ", minmax(min-content, 15vh))";
    for (const i of h.items) {
      const no = C.agotado(i, ms);
      const li = el("li", (i.destacado ? "destacado " : "") + (no ? "agotado " : "") + (i.nombre.length > 26 ? "largo" : ""));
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
  // --- El video ------------------------------------------------------------------------------
  // Se mira que avance de verdad: uno que se cortó, terminó o no deja verse afuera de YouTube no deja la tele en
  // negro. Vuelven los precios, y a los cinco minutos se prueba otra vez.
  const REINTENTO_MS = 5 * 60000, SIN_AVANZAR_MS = 25000;
  let video = null; // {url, nodo, avanzo (cuándo), tiempo, enVivo, fallo (cuándo)}
  function manda(que, args) {
    if (video && video.nodo.contentWindow) video.nodo.contentWindow.postMessage(JSON.stringify(Object.assign({ id: 1, channel: "widget" }, que, args)), "https://www.youtube.com");
  }
  function falla() { if (video && !video.fallo) { video.fallo = Date.now(); video.nodo.remove(); } }
  function avanza(tiempo) { if (video && tiempo > 0 && tiempo !== video.tiempo) { video.tiempo = tiempo; video.avanzo = Date.now(); } }
  addEventListener("message", (m) => {
    if (!video || m.origin !== "https://www.youtube.com" || m.source !== video.nodo.contentWindow) return;
    let d;
    try { d = JSON.parse(m.data); } catch (e) { return; }
    if (d.event === "onError") return falla(); // borrado, privado o sin permiso para verse afuera
    const i = d.info || {};
    if (i.videoData && i.videoData.isLive) video.enVivo = true;
    avanza(i.currentTime || 0);
    const estadoDelVideo = d.event === "onStateChange" ? d.info : i.playerState;
    if (estadoDelVideo !== 0) return;
    if (video.enVivo) falla(); // terminó el partido
    else { manda({ event: "command", func: "seekTo", args: [0, true] }); manda({ event: "command", func: "playVideo", args: [] }); }
  });
  /// La hoja del video, o null si ahora no se puede ver.
  function hojaDeVivo(v) {
    if (navigator.onLine === false) return null;
    if (!video || video.url !== v.url || (video.fallo && Date.now() - video.fallo > REINTENTO_MS)) {
      const e = el(v.tipo === "video" ? "video" : "iframe", "marco");
      video = { url: v.url, nodo: e, avanzo: Date.now(), tiempo: 0, enVivo: false, fallo: 0 };
      const este = video;
      if (v.tipo === "video") {
        e.autoplay = e.loop = e.muted = true;
        e.setAttribute("playsinline", "");
        e.onerror = () => { if (video === este) falla(); };
        e.ontimeupdate = () => { if (video === este) avanza(e.currentTime); };
      } else {
        e.allow = "autoplay; encrypted-media";
        e.referrerPolicy = "strict-origin-when-cross-origin"; // sin esto YouTube no deja verlo
        e.onload = () => { if (video === este) manda({ event: "listening" }); };
      }
      e.src = v.url + (v.tipo === "video" ? "" : "&origin=" + encodeURIComponent(location.origin));
    }
    if (!video.fallo && Date.now() - video.avanzo > SIN_AVANZAR_MS) falla();
    return video.fallo ? null : { clave: "v" + v.url, arma: () => video.nodo, vivo: true };
  }

  let letraDelCartel = 0;
  function hojaDeCartel(ms) {
    const l = (estado.datos.listas || []).find((x) => x.id === cartelDe), items = ((l && l.items) || []).filter((i) => i.nombre);
    const de = Math.max(1, +q.get("de") || 1), n = Math.max(1, +q.get("hoja") || 1), cada = Math.ceil(items.length / de);
    const h = { lista: l || { titulo: "" }, n, de, items: items.slice((n - 1) * cada, n * cada), letra: ["grande", "mediana", "columnas"][letraDelCartel], parada: innerHeight > innerWidth };
    return { clave: "i" + letraDelCartel + JSON.stringify(h), arma: () => hojaDeLista(h, ms) };
  }

  /// Con un corte largo el último turno ya no es el que se llama: leerlo confunde más que no ver ninguno.
  const turnoViejo = () => Date.now() - ultimaVez > CORTE_LARGO_MS;
  /// Todo lo que va rotando en esta tele, ahora: [{clave, arma()}]. Nunca vacío.
  function loQueToca(ms) {
    if (cartelDe) return [hojaDeCartel(ms)];
    const d = estado.datos, r = C.reloj(ms, estado.huso), p = C.pantalla(d, yo);
    if (!p) return [{ clave: "sin", arma: () => cartel(estado.nombre || t("Pantalla"), t("Esta pantalla ya no está en la lista. Elegí otra en el programa.")) }]; // la ventana la ofrece como «una tele que espera»
    const avisos = C.avisos(d, ms);
    const deAvisos = (lista) => lista.map((a) => ({ clave: "a" + JSON.stringify(a), arma: () => cartel(a.texto, "", a.urgente) }));
    if (p.muestra === "vivo" && C.vaElVivo(p, ms)) {
      const v = C.vivo(p.vivo), hojaV = v && hojaDeVivo(v);
      if (hojaV) return [hojaV];
    } else video = null;
    if (p.muestra === "turnos") {
      if (d.turno && d.turno.numero && !turnoViejo()) return [{ clave: "t" + JSON.stringify([d.turno.numero, d.turno.puesto, d.turno.ultimos]), arma: () => hojaDeTurno(d.turno) }];
      const espera = deAvisos(avisos);
      if (turnoViejo()) espera.unshift({ clave: "tv", arma: () => cartel(estado.nombre || "", t("Por ahora, los turnos se llaman en persona")) });
      return espera.length ? espera : [{ clave: "te", arma: () => cartel(estado.nombre || "", t("Enseguida llamamos el próximo turno")) }];
    }
    const listas = C.listasDe(d, p), ahoraVan = p.muestra === "avisos" ? [] : listas.filter((l) => C.enFecha(l, ms) && C.vigente(l.horario, r));
    const parada = innerHeight > innerWidth, letra = p.letra || "grande";
    const hojas = C.hojas(ahoraVan, Math.min(entran, C.porHoja(letra, parada))).map((h) => Object.assign(h, { letra, parada })).map((h) => ({
      clave: "l" + h.n + JSON.stringify([letra, parada, h.lista.titulo, h.de, h.items.map((i) => [i.nombre, i.detalle, C.precio(i, ms), C.agotado(i, ms), i.destacado])]),
      arma: () => hojaDeLista(h, ms),
    }));
    // Con listas, los avisos comunes van abajo; los urgentes y los que abajo no entran, a pantalla entera entre hoja y hoja.
    if (hojas.length) return intercalar(hojas, fotos(p)).concat(deAvisos(avisos.filter((a) => a.urgente || !entraAbajo(a))));
    if (p.muestra === "avisos" && (avisos.length || fotos(p).length)) return intercalar(deAvisos(avisos), fotos(p));
    // Fuera de hora no queda en negro: el nombre del local y cuándo vuelve.
    const px = C.proxima(listas, r);
    const dias = [t("lunes"), t("martes"), t("miércoles"), t("jueves"), t("viernes"), t("sábado"), t("domingo")];
    const cuando = !px ? "" : px.hoy ? llenar(t("Hoy, desde las %1"), px.desde) : llenar(t("Desde las %1"), px.desde) + ", " + dias[px.dia - 1];
    return [{ clave: "c" + cuando, arma: () => cartel(estado.nombre || t("Pantalla"), cuando) }].concat(deAvisos(avisos));
  }

  // Más largo que esto no entra en los dos renglones de abajo.
  const entraAbajo = (a) => a.texto.length <= (innerHeight > innerWidth ? 60 : 105);
  // Con detalles, nombres largos o la franja del turno entran menos renglones: se mide, y lo que no entra pasa a otra hoja.
  let entran = 99;
  const desborda = () => { const u = document.querySelector(".renglones"); return u.scrollHeight > u.clientHeight + 1; };
  addEventListener("resize", () => { entran = 99; firma = ""; });
  function pintar() {
    const ms = ahora();
    // Un tropiezo de la red no se muestra; uno largo se lee desde el mostrador.
    const corte = Date.now() - ultimaVez, sin = corte > CORTE_MS;
    $("corte").hidden = !sin || !!cartelDe || !estado;
    $("corte").className = corte > CORTE_LARGO_MS ? "mucho" : "";
    if (!estado) {
      if (firma !== "nada") { firma = "nada"; $("hoja").replaceChildren(cartel(t("Conectando con el local…"))); }
      return;
    }
    const tema = q.get("tema") || estado.tema;
    if (tema) document.documentElement.dataset.tema = tema;
    const huso = estado.huso || undefined;
    const hhmm = (x) => { try { return new Date(x).toLocaleTimeString("es-AR", { hour: "2-digit", minute: "2-digit", hourCycle: "h23", timeZone: huso }); } catch (e) { return new Date(x).toTimeString().slice(0, 5); } };
    if (sin) $("corte").textContent = llenar(t("Sin conexión desde las %1"), hhmm(ultimaVez + desfase));
    $("hora").textContent = hhmm(ms);

    const van = loQueToca(ms), p = C.pantalla(estado.datos, yo);
    const seg = (p && p.segundos) || SEGUNDOS;
    if (!hojaDesde) hojaDesde = ms;
    if (ms - hojaDesde > seg * 1000 || ms < hojaDesde) { hoja++; hojaDesde = ms; }
    const h = van[hoja % van.length];
    $("pie").hidden = !!h.vivo || !!cartelDe;
    const comunes = h.clave[0] === "a" || h.clave[0] === "c" ? [] : C.avisos(estado.datos, ms).filter((a) => (!a.urgente && entraAbajo(a)) || h.clave[0] === "t");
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
    const n = document.querySelectorAll(".renglones li").length;
    if (cartelDe && n && letraDelCartel < 2 && desborda()) { letraDelCartel++; pintar(); }
    else if (!cartelDe && n > 2 && desborda()) { entran = Math.min(entran, n) - 1; pintar(); }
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
  const suena = (p) => !!p && !deMuestra && (p.muestra === "turnos" || !!p.turno);
  /// ¿Se escucharía un llamado? «ok», «sin sonido» (falta tocar OK una vez) o «sin voz» (no sabe hablar); "" si no llama.
  function sonido(p) {
    if (!suena(p)) return "";
    if (!audio || audio.state !== "running") return "sin sonido";
    return p.voz && !(window.speechSynthesis && speechSynthesis.getVoices().length) ? "sin voz" : "ok";
  }
  function llamar(p, numero, puesto) {
    timbre();
    if (!p.voz || !window.speechSynthesis) return;
    const v = new SpeechSynthesisUtterance(t("Turno") + " " + (p.cifras ? String(numero).split("").join(" ") : numero) + ". " + (puesto || ""));
    v.lang = estado.idioma || "es-AR"; v.rate = 0.9;
    setTimeout(() => speechSynthesis.speak(v), 1300);
  }
  function animar(e) { if (e) { e.classList.remove("suena"); void e.offsetWidth; e.classList.add("suena"); } }
  /// En una tele de precios, el número que se llama va en una franja arriba.
  function franja(p, x) {
    const va = !!(p && p.turno && p.muestra !== "turnos" && x && x.numero && !turnoViejo());
    $("franja").hidden = !va;
    if (va) $("franja").replaceChildren(el("span", "", t("Turno")), el("b", "", x.numero), el("span", "", x.puesto || ""));
  }
  let probado = null;
  function turnoNuevo(p) {
    const x = estado.datos.turno, clave = x && x.numero ? x.numero + "|" + x.puesto + "|" + (x.llamadoMs || 0) : "";
    const de = clave + (p && p.turno) + turnoViejo();
    if ($("franja").dataset.de !== de) { franja(p, x); $("franja").dataset.de = de; }
    document.body.classList.toggle("de-turnos", !!p && p.muestra === "turnos");
    if (!suena(p)) { $("sonido").hidden = true; return; }
    if (audio === null) preparaSonido();
    if (probado !== null && (p.pruebaMs || 0) > probado) llamar(p, "45", t("Probando el sonido"));
    probado = p.pruebaMs || 0;
    if (llamado === null) { llamado = clave; return; } // al prender la tele no se vuelve a llamar al último
    if (clave === llamado) return;
    llamado = clave;
    if (!clave) return;
    llamar(p, x.numero, x.puesto);
    animar($("llamado"));
    animar($("franja"));
  }
  const activa = () => { if (audio) audio.resume(); };
  addEventListener("click", activa);
  addEventListener("keydown", activa);

  recuperar();
  (estado ? idioma() : Promise.resolve()).then(() => { pintar(); preguntar(); });
  setInterval(pintar, 1000);
  // Le avisa al programa que está viva, cuál es y si suena («Vidriera · p2 · ok», ver `teles` en Cartelera.cpp): si se
  // apaga, el programa lo dice.
  if (window.BACanal) {
    window.BACanal.abrir({
      tipo: "pantalla",
      idClave: "cartelera-" + (deMuestra ? "prueba-" : "") + yo,
      clave, // la de su dirección (#k=): así el programa sabe que es ella y no otra que dice serlo
      extra: { p: yo },
      que: () => {
        const p = estado && C.pantalla(estado.datos, yo);
        return [(p && p.nombre) || "OurSigns", (p && p.id) || yo, deMuestra ? "prueba" : ajeno || (estado && !p) ? "quitada" : (sonido(p) || "ok") + (mio ? "" : ", suelta")].join(" · ");
      },
      onMostrar: (url) => { location.href = url; },
    });
  }
  // La tele no se tiene que dormir (donde el navegador lo permite).
  if (navigator.wakeLock) navigator.wakeLock.request("screen").catch(() => {});
})();
