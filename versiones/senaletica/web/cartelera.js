// Las reglas de los carteles: qué lista va a esta hora, qué precio vale ahora, qué aviso sigue
// vigente. Sin red ni página: las usan la tele (pantalla.js), la carta (carta.js) y las pruebas
// (tests/test_version_senaletica.py). Cada tele las aplica con su propio reloj, así el desayuno
// pasa a almuerzo aunque la computadora del local esté apagada.
//
// Los datos son los de estado.oficio (tipo «cartelera»). Anda en el navegador de televisores viejos (Chromium 63, ver
// pantalla.js): sin «?.», «??» ni nada más nuevo.
(function (raiz) {
  "use strict";
  const DIA_MIN = 1440;

  /// {dia: 1 (lunes) … 7 (domingo), min: minutos desde las 0} de un instante en un huso.
  function reloj(ms, huso) {
    const f = new Date(ms);
    // hourCycle llega con Chromium 73: antes de eso, sin hour12 las 20 serían «08 PM» y el desayuno saldría a la noche.
    const op = { weekday: "short", hour: "2-digit", minute: "2-digit", hour12: false, hourCycle: "h23" };
    let partes = null;
    if (huso) {
      try { partes = new Intl.DateTimeFormat("en-US", Object.assign({ timeZone: huso }, op)).formatToParts(f); } catch (e) { partes = null; }
    }
    if (!partes) return { dia: f.getDay() || 7, min: f.getHours() * 60 + f.getMinutes() };
    const v = {};
    for (const p of partes) v[p.type] = p.value;
    return { dia: ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"].indexOf(v.weekday) + 1, min: (+v.hour % 24) * 60 + +v.minute };
  }
  function minutos(hhmm) {
    const m = /^(\d{1,2}):(\d{2})$/.exec(hhmm || "");
    return m && +m[1] < 24 && +m[2] < 60 ? +m[1] * 60 + +m[2] : -1;
  }

  /// ¿Va a esta hora? Sin horario, siempre. Uno que cruza la medianoche es del día en que empieza.
  function vigente(horario, r) {
    if (!horario) return true;
    const desde = minutos(horario.desde), hasta = minutos(horario.hasta);
    const dias = horario.dias && horario.dias.length ? horario.dias : [1, 2, 3, 4, 5, 6, 7];
    const va = (d) => dias.indexOf(d) >= 0;
    if (desde < 0 || hasta < 0 || desde === hasta) return va(r.dia);
    if (desde < hasta) return va(r.dia) && r.min >= desde && r.min < hasta;
    return (va(r.dia) && r.min >= desde) || (va(r.dia === 1 ? 7 : r.dia - 1) && r.min < hasta);
  }

  /// ¿Está en su fecha? La carta de verano empieza y termina un día; sin fechas, siempre.
  const enFecha = (x, ahora) => (!x.desdeMs || ahora >= x.desdeMs) && (!x.hastaMs || ahora < x.hastaMs);

  /// Lo que falta para que empiece la primera de estas listas: {enMin, desde, dia, hoy, fecha}, o null. Mira las fechas de
  /// cada lista (una vencida no vuelve; una de temporada empieza su día) y los días sin horas («martes y miércoles»):
  /// ahí `desde` va vacío. `fecha` (el instante) va cuando falta más de una semana. Sin `ahora`, no mira fechas.
  function proxima(listas, r, ahora) {
    let mejor = null;
    for (const l of listas) {
      if (ahora && l.hastaMs && ahora >= l.hastaMs) continue;
      const h = l.horario, desde = h ? minutos(h.desde) : -1;
      if (!h && !(ahora && l.desdeMs > ahora)) continue;
      const dias = h && h.dias && h.dias.length ? h.dias : [1, 2, 3, 4, 5, 6, 7];
      // Desde el día en que empieza, si es más adelante.
      const primero = ahora && l.desdeMs > ahora ? Math.floor((l.desdeMs - ahora) / 86400000) : 0;
      for (let d = primero; d <= primero + 7; d++) {
        const dia = ((r.dia - 1 + d) % 7) + 1;
        const en = d * DIA_MIN + Math.max(0, desde) - r.min;
        const cuando = ahora ? ahora + en * 60000 : 0;
        if (en <= 0 || dias.indexOf(dia) < 0) continue;
        if (ahora && l.hastaMs && cuando >= l.hastaMs) break;
        if (ahora && !enFecha(l, cuando)) continue;
        if (!mejor || en < mejor.enMin) mejor = { enMin: en, desde: desde >= 0 ? h.desde : "", dia, hoy: d === 0, fecha: d >= 7 ? cuando : 0 };
        break;
      }
    }
    return mejor;
  }

  /// El precio de este momento: el programado vale solo desde su instante.
  function precio(item, ahora) {
    const p = item.proximo;
    if (p && p.precio && p.desdeMs && ahora >= p.desdeMs) return { precio: p.precio, antes: "" };
    return { precio: item.precio || "", antes: item.precioAntes || "" };
  }

  /// ¿No queda? Lo agotado de hoy vuelve solo cuando empieza el día siguiente del local.
  const agotado = (item, ahora) => !!item.agotado && !(item.agotadoHastaMs && ahora >= item.agotadoHastaMs);

  function avisos(datos, ahora) {
    return (datos.avisos || [])
      .filter((a) => a.texto && enFecha(a, ahora))
      .sort((a, b) => (b.urgente ? 1 : 0) - (a.urgente ? 1 : 0));
  }

  /// La tele `id` (o su nombre); null si se quitó. Sin decir cuál, la primera; sin ninguna cargada, una que muestra todo.
  function pantalla(datos, id) {
    const todas = datos.pantallas || [];
    if (id) return todas.find((p) => p.id === id || p.nombre === id) || null;
    return todas[0] ||
           { id: "", nombre: "", muestra: (datos.listas || []).length || !datos.turno ? "listas" : "turnos", listas: [], vivo: "", segundos: 0 };
  }
  /// Las listas de esa tele, en el orden en que se eligieron; sin elegir, todas. `ninguna`: se quitó la única que tenía.
  function listasDe(datos, p) {
    const todas = datos.listas || [];
    if (p.ninguna) return [];
    if (!p.listas || !p.listas.length) return todas;
    return p.listas.map((id) => todas.find((l) => l.id === id)).filter(Boolean);
  }

  /// El video va solo en su horario («hasta las 20»); después, los precios.
  const vaElVivo = (p, ahora) => enFecha({ desdeMs: p.vivoDesdeMs, hastaMs: p.vivoHastaMs }, ahora);

  /// Cuántos renglones entran con la letra elegida. Un televisor parado tiene el alto para más.
  const POR_HOJA = { grande: [7, 9], mediana: [10, 13], columnas: [14, 18] };
  const porHoja = (letra, parada) => (POR_HOJA[letra] || POR_HOJA.grande)[parada ? 1 : 0];

  /// Reparte los renglones en hojas: lo que no entra pasa a otra hoja, nunca se achica la letra.
  function hojas(listas, porHoja) {
    const out = [];
    for (const l of listas) {
      const items = (l.items || []).filter((i) => i.nombre);
      if (!items.length) continue;
      const cuantas = Math.ceil(items.length / porHoja);
      const cada = Math.ceil(items.length / cuantas); // parejas: 9 son 5 y 4, no 8 y 1
      for (let n = 0; n < cuantas; n++) out.push({ lista: l, n: n + 1, de: cuantas, items: items.slice(n * cada, (n + 1) * cada) });
    }
    return out;
  }

  /// La dirección para mostrar un vivo adentro de la tele: {tipo: "marco" | "video", url}, o null si no se puede.
  function vivo(texto) {
    let u;
    try { u = new URL(String(texto || "").trim()); } catch (e) { return null; }
    if (u.protocol !== "https:" && u.protocol !== "http:") return null;
    const host = u.hostname.replace(/^(www|m)\./, "");
    const yt = (x) => (/^[\w-]{6,20}$/.test(x || "") ? { tipo: "marco", url: "https://www.youtube.com/embed/" + x + "?autoplay=1&mute=1&playsinline=1&rel=0&enablejsapi=1" } : null);
    if (host === "youtu.be") return yt(u.pathname.slice(1));
    if (host === "youtube.com" || host === "youtube-nocookie.com") {
      const m = /^\/(?:live|embed|shorts)\/([\w-]+)/.exec(u.pathname);
      return yt(m ? m[1] : u.searchParams.get("v"));
    }
    if (/\.(mp4|webm)$/i.test(u.pathname)) return { tipo: "video", url: u.href };
    return null;
  }

  const api = { reloj, minutos, vigente, proxima, precio, agotado, avisos, enFecha, vaElVivo, porHoja, pantalla, listasDe, hojas, vivo };
  if (typeof module !== "undefined" && module.exports) module.exports = api;
  else raiz.Cartelera = api;
})(typeof window !== "undefined" ? window : globalThis);
