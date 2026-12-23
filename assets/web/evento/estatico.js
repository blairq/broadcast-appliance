// La página guardada en una carpeta (ExportarWeb.cpp): lo que le pediría a la sala está en
// datos.js y se contesta acá, sin red. Así anda en cualquier hosting y también con doble clic.
"use strict";
(() => {
  const datos = window.BAEstatico || {};
  const deRed = window.fetch.bind(window);
  window.fetch = (que, op) => {
    const ruta = String((que && que.url) || que).split("?")[0].replace(/^\//, "");
    if (Object.prototype.hasOwnProperty.call(datos, ruta))
      return Promise.resolve(new Response(JSON.stringify(datos[ruta]), { headers: { "Content-Type": "application/json" } }));
    if (/^(api|comun)\//.test(ruta)) return Promise.resolve(new Response("{}", { status: 404 }));
    return deRed(que, op);
  };
})();
