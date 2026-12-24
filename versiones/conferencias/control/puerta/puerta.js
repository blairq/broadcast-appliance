/* /control/puerta/: quién llegó. La lista es el padrón del evento y la tiene la app: acá se muestra y
   se toca. Se vuelve a pedir después de cada toque y cada diez segundos, por si hay otra puerta. */
(() => {
  "use strict";
  const C = BA.control, POR_VEZ = 60;
  const llenar = (s, ...v) => BAi18n.llenar(s, ...v);
  let gente = null, cupo = 0, ocupado = false, pedido = 0, otra = "", desde = 0;

  // Sin acentos ni mayúsculas: en la puerta se escribe apurado.
  const plano = (s) => String(s || "").normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase().trim();
  const hora = (ms) => new Date(ms).toLocaleTimeString([], { hour: "2-digit", minute: "2-digit", hour12: false });

  // El día del evento cambia a las cinco: la cena que sigue pasada la medianoche es del mismo día.
  const dia = (ms) => { const d = new Date(ms - 5 * 3600000); return [d.getFullYear(), d.getMonth() + 1, d.getDate()].map((n) => String(n).padStart(2, "0")).join("-"); };
  // La hora en que entró hoy, o 0: en un congreso de tres días, cada mañana se cuenta de nuevo.
  function entroHoy(a) {
    if (a.estado !== "llego") return 0;
    const hoy = dia(Date.now()), e = (a.datos || {}).entradas || {};
    return e[hoy] || (a.llegoMs > 0 && dia(a.llegoMs) === hoy ? a.llegoMs : 0);
  }
  const adentro = () => gente.filter(entroHoy).length;
  const seLlama = (nombre) => gente.filter((a) => plano(a.nombre) === plano(nombre)).length;

  async function traer() {
    clearTimeout(pedido);
    try {
      const r = await C.llamar("padron_ver");
      gente = (r.gente || []).filter((a) => !/[‹›]/.test(a.nombre)); // los lugares por llenar de una plantilla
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
      await tocar("padron_cambiar", { id: a.id, datos: { entradas: { ...((a.datos || {}).entradas || {}), [dia(Date.now())]: Date.now() } } });
      C.avisar(llenar(t("Entró %1"), a.nombre));
      $("buscar").value = "";
      pintar();
    }
  }
  // Se tocó por error. Si vino otro día, sigue contando como que asistió.
  function todaviaNo(a) {
    const hoy = dia(Date.now()), entradas = { ...((a.datos || {}).entradas || {}) };
    delete entradas[hoy];
    const otroDia = Object.keys(entradas).length > 0 || (a.llegoMs > 0 && dia(a.llegoMs) !== hoy);
    return tocar("padron_cambiar", { id: a.id, datos: { entradas }, ...(otroDia ? {} : { estado: "confirmo" }) });
  }
  async function anotar() {
    const nombre = $("buscar").value.trim();
    if (!nombre || ocupado) return;
    if (seLlama(nombre) && Date.now() < desde + 500) return; // un doble toque no confirma
    if (seLlama(nombre) && !otra) { otra = plano(nombre); desde = Date.now(); return pintar(); }
    otra = "";
    const r = await tocar("padron_anotar", { nombre, papel: "publico", canal: "presencial" });
    if (r && r.id) entrar({ id: r.id, nombre });
  }

  function nota(texto) { $("nota").textContent = texto; $("nota").hidden = !texto; }
  function fila(a) {
    const li = el("li"), quien = el("div", "quien"), entro = entroHoy(a);
    quien.append(el("strong", "", a.nombre));
    // El correo, solo para distinguir a dos que se llaman igual: este teléfono lo ve cualquiera que pase.
    const papel = { orador: t("Ponente"), panelista: t("Panelista"), prensa: t("Prensa"), staff: t("Organización") }[a.papel];
    const detalle = [entro ? llenar(t("Entró a las %1"), hora(entro)) : "", papel, seLlama(a.nombre) > 1 ? a.contacto : ""].filter(Boolean).join(", ");
    if (detalle) quien.append(el("span", entro ? "adentro" : "", detalle));
    const b = el("button", entro ? "" : "principal", entro ? t("Todavía no") : t("Entró"));
    b.setAttribute("aria-label", b.textContent + ": " + a.nombre);
    b.addEventListener("click", () => (entro ? todaviaNo(a) : entrar(a)));
    li.append(quien, b);
    return li;
  }
  function pintar() {
    if (gente === null) return;
    const busca = plano($("buscar").value);
    const hay = gente.filter((a) => !busca || plano(a.nombre + " " + a.contacto).includes(busca))
      .sort((a, b) => (entroHoy(a) > 0) - (entroHoy(b) > 0) || a.nombre.localeCompare(b.nombre));
    const van = adentro();
    $("cuantos").textContent = cupo ? llenar(t("%1 de %2 lugares"), van, cupo) : gente.length ? llenar(t("%1 de %2 adentro"), van, gente.length) : t("La puerta");
    $("lleno").hidden = !cupo || van < cupo;
    $("lista").replaceChildren(...hay.slice(0, POR_VEZ).map(fila));
    // Con uno parecido se puede igual. Con uno que se llama igual, el primer toque pregunta.
    if (otra !== busca) otra = "";
    $("anotar").hidden = !busca;
    $("anotar").className = seLlama(busca) ? "" : "principal";
    $("anotar").textContent = otra ? t("Ya hay alguien con ese nombre. ¿Es otra persona? Tocá otra vez") : t("Anotar y que pase");
    nota(hay.length ? "" : busca ? t("No está en la lista. Si puede pasar, tocá «Anotar y que pase».")
                                 : t("Todavía no hay nadie en la lista. Al que llega sin inscribirse, escribilo arriba."));
    $("mas").hidden = hay.length <= POR_VEZ;
    $("mas").textContent = llenar(t("Hay %1 más: escribí el nombre para encontrarlos."), hay.length - POR_VEZ);
  }

  $("buscar").addEventListener("input", pintar);
  $("anotar").addEventListener("click", anotar);
  document.addEventListener("visibilitychange", () => { if (!document.hidden && gente !== null) traer(); });

  // Los colores del tema que eligió el evento, como en su página.
  fetch("/api/v1/evento").then((r) => r.json()).then((e) => { if (e.tema) document.documentElement.dataset.tema = e.tema; cupo = Number((e.inscripcion || {}).cupo) || 0; pintar(); }).catch(() => {});

  BA.conexion.arrancar({
    alListo() {
      if (C.puede("padron_ver") && C.puede("padron_acreditar")) return traer();
      BA.conexion.mensaje(t("Este teléfono no puede ver la lista"),
                          t("Ya estaba emparejado para otra cosa. Olvidalo acá y volvé a leer el código de «Recibir»."), true);
    },
  });
})();
