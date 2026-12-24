"use strict";
// La fila al pie de la tarima. Pregunta una vez por segundo; si la cabina no contesta lo dice y no deja marcar: una marca
// que se perdió sin avisar es peor que ir a decirlo.
const TEXTOS = {
  es: { titulo: "La fila", van: (a, b) => `${a} de ${b}`, ahora: "Se está nombrando", sigue: "Sigue", despues: "Después", noVinieron: "No vinieron",
    esta: "Está en su lugar", noVino: "No vino", seguro: (n) => `¿${n} no vino? La fila sigue con quien viene después.`, si: "Sí, no vino", cancelar: "Cancelar",
    llegoAhora: "Llegó: pasa ahora", llegoFinal: "Llegó: va al final", nadie: "No queda nadie por nombrar.", pausa: "La entrega está en pausa.",
    ensayo: "Es un ensayo.", corte: "Sin conexión con la cabina. Avisá con señas hasta que vuelva.", clave: "Este enlace ya no sirve. Pedí el nuevo en la cabina.",
    espera: "Demasiados intentos. Probá en un minuto.", noSePudo: "No se pudo marcar.", vacio: "La cabina todavía no cargó la lista." },
  en: { titulo: "The line", van: (a, b) => `${a} of ${b}`, ahora: "Being called", sigue: "Next", despues: "Then", noVinieron: "Not here",
    esta: "In place", noVino: "Not here", seguro: (n) => `${n} is not here? The line will skip them.`, si: "Yes, not here", cancelar: "Cancel",
    llegoAhora: "Arrived: goes now", llegoFinal: "Arrived: goes last", nadie: "No one left to call.", pausa: "The ceremony is paused.",
    ensayo: "This is a rehearsal.", corte: "No connection to the control desk. Use hand signals until it is back.", clave: "This link no longer works. Ask the control desk for the new one.",
    espera: "Too many attempts. Try again in a minute.", noSePudo: "Could not mark that.", vacio: "The control desk has not loaded the list yet." },
};
const clave = location.hash.slice(1);
let t = TEXTOS[(navigator.language || "es").startsWith("es") ? "es" : "en"];
let ultimo = null, dibujado = "", preguntando = "", ocupado = false, corte = "";
const $ = (id) => document.getElementById(id);

function el(nombre, props, ...hijos) {
  const e = Object.assign(document.createElement(nombre), props || {});
  e.append(...hijos.filter((h) => h !== null));
  return e;
}
function avisar(texto) { $("aviso").textContent = texto; $("aviso").hidden = !texto; }

async function pedir(ruta, cuerpo) {
  const r = await fetch(ruta, { method: cuerpo ? "POST" : "GET", headers: { "X-Fila": clave }, body: cuerpo ? JSON.stringify(cuerpo) : undefined, signal: AbortSignal.timeout(5000) });
  return { codigo: r.status, datos: await r.json().catch(() => ({})) };
}
async function marcar(id, que) {
  if (ocupado) return;
  ocupado = true; preguntando = ""; dibujar();
  let queja = "";
  try {
    const { codigo, datos } = await pedir("marcar", { id, que });
    if (codigo === 200) ultimo = datos; else queja = datos.texto || t.noSePudo;
  } catch (e) { queja = t.corte; }
  ocupado = false; dibujar();
  if (queja) { avisar(queja); setTimeout(() => avisar(corte), 5000); }
}
function boton(texto, hace, mas) {
  const b = el("button", Object.assign({ type: "button", textContent: texto, disabled: ocupado || corte !== "" }, mas || {}));
  b.addEventListener("click", hace);
  return b;
}
function marcas(p) {
  if (preguntando === p.id) return el("div", { className: "botones" }, el("p", { className: "pregunta", textContent: t.seguro(p.nombre) }),
    boton(t.si, () => marcar(p.id, "no_vino"), { className: "fuerte" }), boton(t.cancelar, () => { preguntando = ""; dibujar(); }));
  const esta = boton(t.esta, () => marcar(p.id, p.pie === "esta" ? "falta" : "esta"));
  esta.setAttribute("aria-pressed", String(p.pie === "esta"));
  return el("div", { className: "botones" }, esta, boton(t.noVino, () => { preguntando = p.id; dibujar(); }));
}
const ficha = (p) => [el("strong", { textContent: p.nombre }), p.grupo ? el("span", { className: "chico", textContent: p.grupo }) : null];

function dibujar() {
  const v = ultimo;
  const como = JSON.stringify([v, preguntando, ocupado, corte]);
  if (como === dibujado) return; // no se mueve nada debajo del dedo si no cambió nada
  dibujado = como;
  document.title = $("titulo").textContent = t.titulo;
  if (!v) return;
  document.documentElement.dataset.tema = v.tema;
  $("cuenta").textContent = v.total ? t.van(v.van, v.total) : "";
  // Si se fue de la fila mientras se preguntaba, la pregunta ya no vale.
  if (preguntando && !v.siguen.some((p) => p.id === preguntando)) preguntando = "";
  const [sigue, ...despues] = v.siguen, h = [];
  if (v.ensayo) h.push(el("p", { className: "chico", textContent: t.ensayo }));
  if (v.pausa) h.push(el("p", { className: "chico", textContent: t.pausa }));
  if (v.actual) h.push(el("section", { className: "ahora" }, el("span", { className: "chico", textContent: t.ahora }), ...ficha(v.actual)));
  if (sigue) h.push(el("section", { className: "sigue" }, el("span", { className: "chico", textContent: t.sigue }), ...ficha(sigue), marcas(sigue)));
  else h.push(el("h2", { textContent: v.total ? t.nadie : t.vacio }));
  if (despues.length) h.push(el("h2", { textContent: t.despues }), el("ul", {}, ...despues.map((p) => el("li", {}, ...ficha(p).filter(Boolean).flatMap((x) => [x, " "]), marcas(p)))));
  if (v.ausentes.length) h.push(el("h2", { textContent: t.noVinieron }), el("ul", {}, ...v.ausentes.map((p) => el("li", {}, ...ficha(p).filter(Boolean).flatMap((x) => [x, " "]),
    el("div", { className: "botones" }, boton(t.llegoAhora, () => marcar(p.id, "llego_ahora")), boton(t.llegoFinal, () => marcar(p.id, "llego_final")))))));
  $("hoja").replaceChildren(...h);
}
async function mirar() {
  let espera = 1000;
  if (!ocupado) {
    let ahora = "";
    try {
      const { codigo, datos } = await pedir("estado");
      if (codigo === 200) {
        if (!ocupado) ultimo = datos;
        t = TEXTOS[datos.idioma] || t;
        document.documentElement.lang = datos.idioma;
      } else {
        ahora = codigo === 403 ? t.clave : codigo === 429 ? t.espera : t.corte;
        if (codigo === 403) { ultimo = null; $("hoja").replaceChildren(); $("cuenta").textContent = ""; }
        if (codigo === 403 || codigo === 429) espera = 15000;
      }
    } catch (e) { ahora = t.corte; }
    if (ahora !== corte) { corte = ahora; avisar(corte); }
    dibujar();
  }
  setTimeout(mirar, espera);
}
dibujar();
mirar();
