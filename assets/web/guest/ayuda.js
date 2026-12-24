// La ayuda del invitado: solo texto fijo, en el idioma del invitado (el de la entrada).
"use strict";
BAi18n.iniciar({ contexto: "web/guest", preferir: "navegador" })
  .then(() => fetch("/api/sala"))
  .then((r) => r.json())
  .then((d) => { if (d && d.version) BAi18n.ajustar((texto, idioma) => BAQuien.conQuien(texto, d.version, idioma)); })
  .catch(() => {});
