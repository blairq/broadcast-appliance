// quien.js — quién recibe al invitado, con la palabra de cada sistema.
//
// Los textos de la página dicen «el operador». Al que entra a una clase o a una asamblea lo recibe otra
// persona, y «operador» no le dice nada: se cambia esa palabra en el texto ya traducido, según la
// versión que contesta /api/sala. Lo mismo «la conferencia»: es una clase, una asamblea, una reunión.
// En la completa quedan las de siempre. Los idiomas que no están acá, también.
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
  /// A qué se entra. En español, siempre femenina: así «la» y «una» no cambian.
  const QUE = {
    maestros: { es: "clase", en: "class" },
    reuniones: { es: "reunión", en: "meeting" },
    asambleas: { es: "asamblea", en: "assembly" },
    gobierno: { es: "sesión", en: "session" },
    actos: { es: "ceremonia", en: "ceremony" },
    deportes: { es: "transmisión", en: "broadcast" },
    iglesias: { es: "celebración", en: "service" },
    creadores: { es: "transmisión", en: "stream" },
  };
  /// Donde ya se sabe quién es cada uno: «Sobre vos» y «Contacto» no se preguntan.
  const SIN_DATOS = ["maestros", "asambleas", "reuniones", "iglesias"];
  const pideDatos = (version) => !SIN_DATOS.includes(version);
  const mayuscula = (s) => s.charAt(0).toUpperCase() + s.slice(1);

  /// El texto con la palabra de esa versión, o tal cual.
  function conQuien(texto, version, idioma) {
    const lengua = String(idioma || "es").split("-")[0];
    const q = (QUIEN[version] || {})[lengua], que = (QUE[version] || {})[lengua];
    if (que) texto = lengua === "en" ? texto.replace(/\b([Cc])onference\b/g, (m, c) => (c === "C" ? mayuscula(que) : que))
                                     : texto.replace(/\b([Cc])onferencia\b/g, (m, c) => (c === "C" ? mayuscula(que) : que));
    if (!q) return texto;
    if (lengua === "en") return texto.replace(/\b([Tt])he (?:operator|production team|crew)\b/g, (m, t) => (t === "T" ? mayuscula(q) : q));
    return texto.replace(/\b(al|del|el|El) operador\b/g, (m, a) =>
      a === "al" ? "a " + q : a === "del" ? "de " + q : a === "El" ? mayuscula(q) : q).replace(/\bla producción\b/g, q);
  }
  if (typeof window !== "undefined") window.BAQuien = { conQuien, pideDatos };
  if (typeof module !== "undefined") module.exports = { conQuien, pideDatos, QUIEN, QUE };
})();
