// La tele de OurSigns (pantalla.html). Pregunta por los datos, los guarda y dibuja la hoja que toca.
// Regla de oro: con algo guardado, nunca queda en negro ni con un cartel de error para el cliente.
//
// Anda en el navegador de televisores viejos: Chromium 63 (Samsung 2019, LG 2020) para arriba. Nada más nuevo:
// ni «?.», «??», replaceChildren, AbortController sin preguntar si está, ni lo que lista
// tests/test_version_senaletica.py (test_la_tele_anda_en_televisores_viejos), que revisa todo lo que carga pantalla.html.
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
  let hoja = 0, hojaDesde = 0, firma = "", guardadoMs = 0;
  let roto = "";        // por qué no se pudo dibujar: la tele no le dice «anda» al programa
  let fresco = false;   // ya contestó el local desde que se prendió (lo guardado no anuncia turnos)
  const ahora = () => Date.now() + desfase;
  /// Vacía el nodo y pone estos (replaceChildren no existe antes de Chromium 86).
  function poner(nodo) {
    while (nodo.firstChild) nodo.removeChild(nodo.firstChild);
    for (let i = 1; i < arguments.length; i++) nodo.appendChild(arguments[i]);
  }

  function guardar() {
    guardadoMs = Date.now();
    try { localStorage.setItem(GUARDADO, JSON.stringify({ estado, desfase, ultimaVez })); } catch (e) { /* sin lugar: sigue con lo que tiene en memoria */ }
  }
  function recuperar() {
    try {
      const g = JSON.parse(localStorage.getItem(GUARDADO) || "null");
      if (g && g.estado) { estado = g.estado; desfase = g.desfase || 0; ultimaVez = g.ultimaVez || 0; }
    } catch (e) { /* nada guardado */ }
  }

  async function preguntar() {
    // Sin AbortController (antes de Chromium 66) no se corta a los 8 s, pero se sigue preguntando igual.
    const corta = typeof AbortController === "function" ? new AbortController() : null;
    const reloj = corta ? setTimeout(() => corta.abort(), 8000) : 0;
    const op = corta ? { cache: "no-store", signal: corta.signal } : { cache: "no-store" };
    try {
      const r = await fetch("/api/v1/evento", op);
      const e = r.ok ? await r.json() : null;
      if (e) {
        if (e.ahoraMs) desfase = e.ahoraMs - Date.now();
        // Mientras el programa arranca contesta sin estos datos, y con otro lugar abierto, con los de ese otro: vale lo
        // guardado, y es un corte como cualquiera, porque un cambio de precio no llega.
        const esCartelera = e.activo && e.oficio && e.oficio.tipo === "cartelera";
        ajeno = !!esCartelera && !deMuestra && !!mio && e.oficio.datos.lugar !== mio;
        if (esCartelera && !ajeno) {
          if (e.parteConClave && clave) {
            const c = await fetch("/api/v1/evento/reservado", Object.assign({ headers: { "X-BA-Pagina": clave } }, op));
            if (c.ok) e.oficio = (await c.json()).oficio || e.oficio;
          }
          ultimaVez = Date.now();
          fresco = true;
          const nuevo = { nombre: e.nombre || "", huso: e.huso || "", idioma: e.idioma || "", tema: e.tema || "", datos: e.oficio.datos };
          if (JSON.stringify(nuevo) !== JSON.stringify(estado)) {
            const otroIdioma = !estado || estado.idioma !== nuevo.idioma;
            estado = nuevo;
            entran = 99;
            guardar();
            if (otroIdioma) await idioma();
          } else if (Date.now() - guardadoMs > 60000) guardar(); // «Sin conexión desde las…» dice la hora de verdad después de recargar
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
  // negro. Vuelven los precios y se prueba otra vez más tarde, con los precios a la vista: el video carga detrás
  // (#vivo, transparente) y entra solo cuando avanza. Cada falla seguida espera el doble, hasta una hora, y la tele le
  // dice al programa «sin video».
  const REINTENTO_MS = 5 * 60000, REINTENTO_MAX_MS = 60 * 60000, SIN_AVANZAR_MS = 25000;
  let video = null; // {url, nodo, creado, avanzo (cuándo), tiempo, listo, enVivo, fallo (cuándo), fallas}
  function manda(que, args) {
    if (video && video.nodo.contentWindow) video.nodo.contentWindow.postMessage(JSON.stringify(Object.assign({ id: 1, channel: "widget" }, que, args)), "https://www.youtube.com");
  }
  function falla() {
    if (!video || video.fallo) return;
    video.fallo = Date.now();
    video.fallas++;
    if (video.nodo.parentNode) video.nodo.parentNode.removeChild(video.nodo);
  }
  function avanza(tiempo) {
    if (video && tiempo > 0 && tiempo !== video.tiempo) {
      if (video.tiempo > 0 || Date.now() - video.creado > 1500) { video.listo = true; video.fallas = 0; }
      video.tiempo = tiempo;
      video.avanzo = Date.now();
    }
  }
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
  function cargar(v, fallas) {
    const e = el(v.tipo === "video" ? "video" : "iframe", "marco");
    video = { url: v.url, nodo: e, creado: Date.now(), avanzo: Date.now(), tiempo: 0, listo: false, enVivo: false, fallo: 0, fallas: fallas };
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
    poner($("vivo"), e); // un iframe que se mueve de lugar se vuelve a cargar: queda siempre ahí
  }
  /// La hoja del video, o null si ahora no se puede ver (y se ven los precios).
  function hojaDeVivo(v) {
    if (navigator.onLine === false) return null;
    if (!video || video.url !== v.url) cargar(v, 0);
    else if (video.fallo && Date.now() - video.fallo > Math.min(REINTENTO_MAX_MS, REINTENTO_MS * Math.pow(2, video.fallas - 1))) cargar(v, video.fallas);
    if (!video.fallo && Date.now() - video.avanzo > SIN_AVANZAR_MS) falla();
    return video.fallo || !video.listo ? null : { clave: "v" + v.url, arma: () => el("div"), vivo: true };
  }
  /// Un video que no se ve hace rato: lo dice la ventana.
  const sinVideo = () => !!video && video.fallas >= 2;
  function sacarVideo() { if (video) { video = null; poner($("vivo")); } }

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
    // Un urgente ocupa toda la pantalla en cualquier tele (precios, turnos, avisos o un video), solo, hasta que se saca o
    // vence. Un turno que se llama mientras tanto suena y va en la franja de arriba.
    const urgentes = avisos.filter((a) => a.urgente);
    if (urgentes.length) { sacarVideo(); return deAvisos(urgentes); }
    if (p.muestra === "vivo" && C.vaElVivo(p, ms)) {
      const v = C.vivo(p.vivo), hojaV = v && hojaDeVivo(v);
      if (hojaV) return [hojaV];
    } else sacarVideo();
    if (p.muestra === "turnos") {
      const x = enPantalla(d.turno);
      if (x && !turnoViejo()) return [{ clave: "t" + JSON.stringify([x.numero, x.puesto, x.ultimos]), arma: () => hojaDeTurno(x) }];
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
    const px = C.proxima(listas, r, ms);
    const dias = [t("lunes"), t("martes"), t("miércoles"), t("jueves"), t("viernes"), t("sábado"), t("domingo")];
    const fecha = px && px.fecha ? diaYMes(px.fecha) : "";
    const que = px ? fecha || dias[px.dia - 1] : "";
    const cuando = !px ? "" : !px.desde ? llenar(t("Vuelve el %1"), que) : px.hoy ? llenar(t("Hoy, desde las %1"), px.desde) : llenar(t("Desde las %1"), px.desde) + ", " + que;
    return [{ clave: "c" + cuando, arma: () => cartel(estado.nombre || t("Pantalla"), cuando) }].concat(deAvisos(avisos));
  }

  // Más largo que esto no entra en los dos renglones de abajo.
  const entraAbajo = (a) => a.texto.length <= (innerHeight > innerWidth ? 60 : 105);
  // Con detalles, nombres largos o la franja del turno entran menos renglones: se mide, y lo que no entra pasa a otra hoja.
  let entran = 99;
  const desborda = () => { const u = document.querySelector(".renglones"); return u.scrollHeight > u.clientHeight + 1; };
  addEventListener("resize", () => { entran = 99; firma = ""; });
  /// «10/1» de un instante, en el huso del local.
  function diaYMes(x) {
    try { return new Date(x).toLocaleDateString("es-AR", { day: "numeric", month: "numeric", timeZone: estado.huso || undefined }); } catch (e) { const f = new Date(x); return f.getDate() + "/" + (f.getMonth() + 1); }
  }
  function pintar() {
    try {
      dibujar();
      roto = "";
    } catch (e) {
      // Algo que este navegador no sabe hacer: la tele no dice «anda» y el programa la cuenta como caída.
      roto = String((e && e.message) || e);
      if (window.console) console.error(e);
    }
  }
  function dibujar() {
    const ms = ahora();
    // Un tropiezo de la red no se muestra; uno largo se lee desde el mostrador.
    const corte = Date.now() - ultimaVez, sin = corte > CORTE_MS;
    $("corte").hidden = !sin || !!cartelDe || !estado;
    $("corte").className = corte > CORTE_LARGO_MS ? "mucho" : "";
    if (!estado) {
      if (firma !== "nada") { firma = "nada"; poner($("hoja"), cartel(t("Conectando con el local…"))); }
      return;
    }
    const tema = q.get("tema") || estado.tema;
    if (tema) document.documentElement.dataset.tema = tema;
    const huso = estado.huso || undefined;
    const hhmm = (x) => { try { return new Date(x).toLocaleTimeString("es-AR", { hour: "2-digit", minute: "2-digit", hour12: false, hourCycle: "h23", timeZone: huso }); } catch (e) { return new Date(x).toTimeString().slice(0, 5); } };
    if (sin) $("corte").textContent = llenar(t("Sin conexión desde las %1"), hhmm(ultimaVez + desfase));
    $("hora").textContent = hhmm(ms);

    const p = C.pantalla(estado.datos, yo);
    turnoNuevo(p, ms);
    const van = loQueToca(ms);
    const seg = (p && p.segundos) || SEGUNDOS;
    if (!hojaDesde) hojaDesde = ms;
    if (ms - hojaDesde > seg * 1000 || ms < hojaDesde) { hoja++; hojaDesde = ms; }
    const h = van[hoja % van.length];
    $("pie").hidden = !!h.vivo || !!cartelDe;
    $("vivo").className = h.vivo ? "ve" : "";
    const comunes = h.clave[0] === "a" || h.clave[0] === "c" ? [] : C.avisos(estado.datos, ms).filter((a) => (!a.urgente && entraAbajo(a)) || h.clave[0] === "t");
    $("aviso").textContent = comunes.length ? comunes[Math.floor(ms / 1000 / seg) % comunes.length].texto : "";
    if (h.clave !== firma) {
      firma = h.clave;
      const m = $("hoja");
      poner(m, h.arma());
      m.classList.remove("entra");
      void m.offsetWidth; // vuelve a empezar la entrada
      m.classList.add("entra");
    }
    if (animarYa) { animarYa = false; animar($("llamado")); animar($("franja")); }
    const n = document.querySelectorAll(".renglones li").length;
    if (cartelDe && n && letraDelCartel < 2 && desborda()) { letraDelCartel++; dibujar(); }
    else if (!cartelDe && n > 2 && desborda()) { entran = Math.min(entran, n) - 1; dibujar(); }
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
  // --- Varios llamados seguidos -----------------------------------------------------------------
  // La tele pregunta cada dos segundos: dos puestos que llaman casi juntos llegan en la misma respuesta. Cada llamado
  // se anuncia por su instante (no comparando números), uno detrás de otro y unos segundos grande. Lo que se llamó antes
  // de prender la tele, o hace más de un minuto (volvió la red), no se anuncia. Deshacer no anuncia nada.
  const ANUNCIO_MS = 6000, VIEJO_MS = 60000;
  let anunciado = null; // el instante del último que se anunció
  let anuncio = null;   // {numero, puesto, ms, hasta}: el que está grande ahora, si no es el último
  let animarYa = false;
  function llamados(x) {
    if (!x || !x.numero) return [];
    const todos = [{ numero: x.numero, puesto: x.puesto, ms: x.llamadoMs || 0 }];
    for (const u of x.ultimos || []) todos.push({ numero: u.numero, puesto: u.puesto, ms: u.llamadoMs || 0 });
    return todos.filter((c) => c.ms).sort((a, b) => a.ms - b.ms);
  }
  /// El turno como se ve ahora: el que se está anunciando, grande, y los demás abajo.
  function enPantalla(x) {
    if (!x || !x.numero) return null;
    if (!anuncio || anuncio.ms === x.llamadoMs) return x;
    const resto = [{ numero: x.numero, puesto: x.puesto }].concat(x.ultimos || []).filter((u) => !(u.numero === anuncio.numero && u.puesto === anuncio.puesto));
    return { numero: anuncio.numero, puesto: anuncio.puesto, ultimos: resto };
  }
  /// En una tele de precios, el número que se llama va en una franja arriba. En una de turnos, solo mientras un urgente ocupa la pantalla.
  function franja(p, x, urgente) {
    const va = !!(p && x && x.numero && !turnoViejo() && (p.muestra === "turnos" ? urgente : p.turno));
    $("franja").hidden = !va;
    if (va) poner($("franja"), el("span", "", t("Turno")), el("b", "", x.numero), el("span", "", x.puesto || ""));
  }
  let probado = null;
  function turnoNuevo(p, ms) {
    const x = estado.datos.turno, lista = llamados(x), ultimo = lista.length ? lista[lista.length - 1].ms : 0;
    if (anuncio && Date.now() >= anuncio.hasta) anuncio = null;
    if (anunciado === null) { if (fresco) anunciado = ultimo; } // al prender la tele no se vuelve a llamar al último
    else if (ultimo < anunciado) anunciado = ultimo; // se deshizo uno: lo que queda ya se anunció
    else if (!anuncio && suena(p)) {
      const sig = lista.find((c) => c.ms > anunciado && c.ms > ms - VIEJO_MS);
      anunciado = sig ? sig.ms : ultimo;
      if (sig) {
        if (sig.ms !== ultimo) anuncio = { numero: sig.numero, puesto: sig.puesto, ms: sig.ms, hasta: Date.now() + ANUNCIO_MS };
        llamar(p, sig.numero, sig.puesto);
        animarYa = true;
      }
    }
    const urgente = C.avisos(estado.datos, ms).some((a) => a.urgente), ve = enPantalla(x);
    const de = (ve ? ve.numero + "|" + ve.puesto : "") + (p && p.turno) + (p && p.muestra) + urgente + turnoViejo();
    if ($("franja").dataset.de !== de) { franja(p, ve, urgente); $("franja").dataset.de = de; }
    document.body.classList.toggle("de-turnos", !!p && p.muestra === "turnos");
    if (!suena(p)) { $("sonido").hidden = true; return; }
    if (audio === null) preparaSonido();
    if (probado !== null && (p.pruebaMs || 0) > probado) llamar(p, "45", t("Probando el sonido"));
    probado = p.pruebaMs || 0;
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
        // «no dibuja»: algo de esta página no anda en este navegador; el programa la cuenta como caída.
        const como = deMuestra ? "prueba" : ajeno || (estado && !p) ? "quitada"
          : (roto ? "no dibuja" : sonido(p) || (sinVideo() ? "sin video" : "ok")) + reloj() + (mio ? "" : ", suelta");
        return [(p && p.nombre) || "OurSigns", (p && p.id) || yo, como].join(" · ");
      },
      onMostrar: (url) => { location.href = url; },
    });
  }
  // Cuánto difiere la hora de la computadora de la de este televisor, desde 10 minutos: si todas las teles ven lo mismo,
  // la que está mal es la computadora (después de un corte de luz) y la ventana lo dice.
  function reloj() {
    const min = Math.round(desfase / 60000);
    return estado && Math.abs(min) >= 10 ? ", reloj " + min : "";
  }
  // La tele no se tiene que dormir. El pedido del navegador (wakeLock) solo existe con https, y por la red del local la
  // tele entra por http: ahí se pasa un video mudo de un cuadro, que es lo que mantiene despierto a muchos televisores.
  // El apagado automático y el ahorro de energía del televisor igual se sacan en su menú (lo pide «Ponerla»).
  // Cuatro segundos negros de 16×16 en H.264 (lo que reproduce cualquier televisor), sin sonido: 1,5 kB.
  const DESPIERTA = "data:video/mp4;base64,AAAAIGZ0eXBpc29tAAACAGlzb21pc28yYXZjMW1wNDEAAAMzbW9vdgAAAGxtdmhkAAAAAAAAAAAAAAAAAAAD6AAAD6AAAQAAAQAAAAAAAAAAAAAAAAEAAAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAgAAAl10cmFrAAAAXHRraGQAAAADAAAAAAAAAAAAAAABAAAAAAAAD6AAAAAAAAAAAAAAAAAAAAAAAAEAAAAAAAAAAAAAAAAAAAABAAAAAAAAAAAAAAAAAABAAAAAABAAAAAQAAAAAAAkZWR0cwAAABxlbHN0AAAAAAAAAAEAAA+gAAAAAAABAAAAAAHVbWRpYQAAACBtZGhkAAAAAAAAAAAAAAAAAABAAAABAABVxAAAAAAALWhkbHIAAAAAAAAAAHZpZGUAAAAAAAAAAAAAAABWaWRlb0hhbmRsZXIAAAABgG1pbmYAAAAUdm1oZAAAAAEAAAAAAAAAAAAAACRkaW5mAAAAHGRyZWYAAAAAAAAAAQAAAAx1cmwgAAAAAQAAAUBzdGJsAAAAuHN0c2QAAAAAAAAAAQAAAKhhdmMxAAAAAAAAAAEAAAAAAAAAAAAAAAAAAAAAABAAEABIAAAASAAAAAAAAAABFUxhdmM2MC4zMS4xMDIgbGlieDI2NAAAAAAAAAAAAAAAGP//AAAALmF2Y0MBQsAe/+EAFmdCwB7ZHsBEAAADAAQAAAMACDxYuSABAAVoy4PEyAAAABBwYXNwAAAAAQAAAAEAAAAUYnRydAAAAAAAAAVSAAAFUgAAABhzdHRzAAAAAAAAAAEAAAAEAABAAAAAABRzdHNzAAAAAAAAAAEAAAABAAAAHHN0c2MAAAAAAAAAAQAAAAEAAAAEAAAAAQAAACRzdHN6AAAAAAAAAAAAAAAEAAACiQAAAAsAAAALAAAACgAAABRzdGNvAAAAAAAAAAEAAANjAAAAYnVkdGEAAABabWV0YQAAAAAAAAAhaGRscgAAAAAAAAAAbWRpcmFwcGwAAAAAAAAAAAAAAAAtaWxzdAAAACWpdG9vAAAAHWRhdGEAAAABAAAAAExhdmY2MC4xNi4xMDAAAAAIZnJlZQAAArFtZGF0AAACcgYF//9u3EXpvebZSLeWLNgg2SPu73gyNjQgLSBjb3JlIDE2NCByMzEwOCAzMWUxOWY5IC0gSC4yNjQvTVBFRy00IEFWQyBjb2RlYyAtIENvcHlsZWZ0IDIwMDMtMjAyMyAtIGh0dHA6Ly93d3cudmlkZW9sYW4ub3JnL3gyNjQuaHRtbCAtIG9wdGlvbnM6IGNhYmFjPTAgcmVmPTMgZGVibG9jaz0xOi0zOi0zIGFuYWx5c2U9MHgxOjB4MTExIG1lPWhleCBzdWJtZT03IHBzeT0xIHBzeV9yZD0yLjAwOjAuNzAgbWl4ZWRfcmVmPTEgbWVfcmFuZ2U9MTYgY2hyb21hX21lPTEgdHJlbGxpcz0xIDh4OGRjdD0wIGNxbT0wIGRlYWR6b25lPTIxLDExIGZhc3RfcHNraXA9MSBjaHJvbWFfcXBfb2Zmc2V0PS00IHRocmVhZHM9MSBsb29rYWhlYWRfdGhyZWFkcz0xIHNsaWNlZF90aHJlYWRzPTAgbnI9MCBkZWNpbWF0ZT0xIGludGVybGFjZWQ9MCBibHVyYXlfY29tcGF0PTAgY29uc3RyYWluZWRfaW50cmE9MCBiZnJhbWVzPTAgd2VpZ2h0cD0wIGtleWludD0yNTAga2V5aW50X21pbj0xIHNjZW5lY3V0PTQwIGludHJhX3JlZnJlc2g9MCByY19sb29rYWhlYWQ9NDAgcmM9Y3JmIG1idHJlZT0xIGNyZj0yMy4wIHFjb21wPTAuNjAgcXBtaW49MCBxcG1heD02OSBxcHN0ZXA9NCBpcF9yYXRpbz0xLjQwIGFxPTE6MS4yMACAAAAAD2WIhAXzn///D0UAAVefgAAAAAdBmjgL5zqAAAAAB0GaVAL5zqAAAAAGQZpgF851";
  function despierta() {
    if (document.hidden) return;
    if (navigator.wakeLock && window.isSecureContext) { navigator.wakeLock.request("screen").catch(() => {}); return; }
    let v = $("despierta");
    if (!v) {
      v = el("video");
      v.id = "despierta";
      v.muted = v.loop = true;
      v.setAttribute("playsinline", "");
      v.setAttribute("aria-hidden", "true");
      v.src = DESPIERTA;
      document.body.appendChild(v);
    }
    // Si el navegador no lo pasa, la tele igual muestra lo suyo.
    try { const r = v.play(); if (r && r.catch) r.catch(() => {}); } catch (e) { /* sin video para despertarla */ }
  }
  if (!deMuestra) {
    despierta();
    document.addEventListener("visibilitychange", despierta); // el pedido se pierde cada vez que la página deja de verse
  }
})();
