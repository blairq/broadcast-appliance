/* /control/puerta/: quién llegó. La lista es el padrón del evento y la tiene la app: acá se muestra y
   se toca. Se vuelve a pedir después de cada toque y cada diez segundos, por si hay otra puerta. */
(() => {
  "use strict";
  const C = BA.control, POR_VEZ = 60;
  const llenar = (s, ...v) => BAi18n.llenar(s, ...v);
  let gente = null, resumen = {}, ocupado = false, pedido = 0;

  // Sin acentos ni mayúsculas: en la puerta se escribe apurado.
  const plano = (s) => String(s || "").normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase().trim();
  const hora = (ms) => new Date(ms).toLocaleTimeString([], { hour: "2-digit", minute: "2-digit", hour12: false });

  async function traer() {
    clearTimeout(pedido);
    try {
      const r = await C.llamar("padron_ver");
      gente = r.gente || [];
      resumen = r.resumen || {};
      pintar();
    } catch (e) { if (gente === null) nota(e.message); }
    pedido = setTimeout(() => { if (!document.hidden) traer(); }, 10000);
  }
  async function tocar(herramienta, args) {
    if (ocupado) return null;
    ocupado = true;
    try { return await C.hacer(herramienta, args); }
    catch (_) { return null; } // el aviso ya salió
    finally { ocupado = false; traer(); }
  }
  async function entrar(a) {
    if (await tocar("padron_acreditar", { id: a.id, porDonde: "mostrador" })) {
      C.avisar(llenar(t("Entró %1"), a.nombre));
      $("buscar").value = "";
      pintar();
    }
  }
  const todaviaNo = (a) => tocar("padron_cambiar", { id: a.id, estado: "confirmo" });
  async function anotar() {
    const nombre = $("buscar").value.trim();
    if (!nombre) return;
    const r = await tocar("padron_anotar", { nombre, papel: "publico", canal: "presencial" });
    if (r && r.id) entrar({ id: r.id, nombre });
  }

  function nota(texto) { $("nota").textContent = texto; $("nota").hidden = !texto; }
  function fila(a) {
    const li = el("li"), quien = el("div", "quien"), adentro = a.estado === "llego";
    quien.append(el("strong", "", a.nombre));
    const detalle = adentro && a.llegoMs ? llenar(t("Entró a las %1"), hora(a.llegoMs)) : a.contacto;
    if (detalle) quien.append(el("span", adentro ? "adentro" : "", detalle));
    const b = el("button", adentro ? "" : "principal", adentro ? t("Todavía no") : t("Entró"));
    b.setAttribute("aria-label", b.textContent + ": " + a.nombre);
    b.addEventListener("click", () => (adentro ? todaviaNo(a) : entrar(a)));
    li.append(quien, b);
    return li;
  }
  function pintar() {
    if (gente === null) return;
    const busca = plano($("buscar").value);
    const hay = gente.filter((a) => !busca || plano(a.nombre + " " + a.contacto).includes(busca))
      .sort((a, b) => (a.estado === "llego") - (b.estado === "llego") || a.nombre.localeCompare(b.nombre));
    $("cuantos").textContent = gente.length ? llenar(t("%1 de %2 adentro"), resumen.presentes || 0, resumen.total || 0) : t("La puerta");
    $("lista").replaceChildren(...hay.slice(0, POR_VEZ).map(fila));
    $("anotar").hidden = !busca || hay.length > 0;
    nota(hay.length ? "" : busca ? t("No está en la lista. Si puede pasar, tocá «Anotar y que pase».")
                                 : t("Todavía no hay nadie en la lista. Al que llega sin inscribirse, escribilo arriba."));
    $("mas").hidden = hay.length <= POR_VEZ;
    $("mas").textContent = llenar(t("Hay %1 más: escribí el nombre para encontrarlos."), hay.length - POR_VEZ);
  }

  $("buscar").addEventListener("input", pintar);
  $("anotar").addEventListener("click", anotar);
  document.addEventListener("visibilitychange", () => { if (!document.hidden && gente !== null) traer(); });

  // Los colores del tema que eligió el evento, como en su página.
  fetch("/api/v1/evento").then((r) => r.json()).then((e) => { if (e.tema) document.documentElement.dataset.tema = e.tema; }).catch(() => {});

  BA.conexion.arrancar({
    alListo() {
      if (C.puede("padron_ver") && C.puede("padron_acreditar")) return traer();
      BA.conexion.mensaje(t("Este teléfono no puede ver la lista"),
                          t("Ya estaba emparejado para otra cosa. Olvidalo acá y volvé a leer el código de «Recibir»."), true);
    },
  });
})();
