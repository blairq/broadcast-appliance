// quien.js — quién recibe al invitado, con la palabra de cada sistema.
//
// Los textos de la página dicen «el operador». Al que entra a una clase o a una asamblea lo recibe otra
// persona, y «operador» no le dice nada: se cambia esa palabra en el texto ya traducido, según la
// versión que contesta /api/sala. En la completa queda «el operador». Los idiomas que no están acá,
// también.
(function () {
  "use strict";
  const QUIEN = {
    maestros: { es: "tu docente", en: "your teacher" },
    reuniones: { es: "quien organiza", en: "the organizer" },
    asambleas: { es: "la mesa", en: "the board" },
    gobierno: { es: "la mesa", en: "the clerk" },
    conferencias: { es: "la organización", en: "the event team" },
    actos: { es: "la organización", en: "the event team" },
    deportes: { es: "la organización", en: "the event team" },
    iglesias: { es: "quien te recibe", en: "the host" },
    creadores: { es: "quien conduce", en: "the host" },
  };
  const mayuscula = (s) => s.charAt(0).toUpperCase() + s.slice(1);

  /// El texto con la palabra de esa versión, o tal cual.
  function conQuien(texto, version, idioma) {
    const lengua = String(idioma || "es").split("-")[0];
    const q = (QUIEN[version] || {})[lengua];
    if (!q) return texto;
    if (lengua === "en") return texto.replace(/\b([Tt])he operator\b/g, (m, t) => (t === "T" ? mayuscula(q) : q));
    return texto.replace(/\b(al|del|el|El) operador\b/g, (m, a) =>
      a === "al" ? "a " + q : a === "del" ? "de " + q : a === "El" ? mayuscula(q) : q);
  }
  if (typeof window !== "undefined") window.BAQuien = { conQuien };
  if (typeof module !== "undefined") module.exports = { conQuien, QUIEN };
})();
