#!/usr/bin/env python3
"""Las plantillas de OurClass (versiones/maestros/plantillas): las de assets/demo con las escenas y los temas de un
docente. Solo escribe lo que cambia (escenas, temas y lista vacía): lo demás sale de la plantilla de siempre.

    .venv/bin/python tools/generar/plantillas_clase.py
"""
import json
import pathlib
import shutil

import plantillas as P

RAIZ = pathlib.Path(__file__).resolve().parents[2]
DESTINO = RAIZ / "versiones/maestros/plantillas"
INGLES = {
    "Espera": "Waiting", "Yo": "Me", "Lámina": "Slide", "Pizarrón": "Board", "Mi pantalla": "My screen",
    "El que pregunta": "Who is asking", "Todos": "Everyone", "Pantalla del aula": "Classroom screen", "Cierre": "Closing",
    "Mesa de trabajo": "Worktable", "Cámara": "Camera", "Pantalla": "Screen", "QR de la clase": "Class QR",
    "Alumno que pregunta": "Student asking", **{"Alumno %d" % n: "Student %d" % n for n in range(1, 7)},
    "Fondo": "Background",
    "Placa de espera": "Waiting card", "Placa de cierre": "Closing card",
    "La clase ya empieza": "Class is about to start", "Prepará la carpeta": "Get your folder ready",
    "Hasta la próxima": "See you next time", "Los materiales y la tarea están en la página de la clase": "Materials and homework are on the class page",
    "Al aire: %s": "On air: %s",
    "Repaso": "Review", "Tema 1": "Topic 1", "Tema 2": "Topic 2", "Preguntas": "Questions", "Cierre y tarea": "Wrap-up and homework",
    "Presentación": "Introduction", "Demostración": "Demonstration", "A practicar": "Practice", "Puesta en común": "Sharing",
}


def yo(nombre="Yo"):
    return P.escena(nombre, [P.camara()])


def lamina():
    """La lámina entera y el docente en un rincón, sin pisarla."""
    return P.escena("Lámina", [P.fondo(), P.fuente("ba_pdf", "Lámina", (0, 0, 0.78, 1), {"documento": "", "pagina": 1}),
                               P.camara(rect=(0.79, 0.70, 0.20, 0.27))])


def pantalla():
    return P.escena("Mi pantalla", [P.fondo(), P.fuente("screen_capture", "Pantalla", (0, 0, 1, 1), {"show_cursor": True}),
                                    P.camara(rect=(0.79, 0.70, 0.20, 0.27))])


def pregunta():
    """El alumno con la palabra: la sala lo pone en el lugar del orador (Room::putOnAirLocked, `defaultSlot`, 1 de
    fábrica), o sea BA.Guest.1. BA.Remoto es de la sesión remota de las asambleas, que OurClass no trae."""
    return P.escena("El que pregunta", [P.fondo(), P.sala("guest", 1, "Alumno que pregunta", (0, 0, 0.70, 1)),
                                        P.camara(rect=(0.71, 0.35, 0.28, 0.30))])


def todos(n):
    cols, filas = (2, 2) if n == 4 else (3, 2)
    return P.escena("Todos", [P.fondo()] + [P.sala("guest", i + 1, "Alumno %d" % (i + 1), (i % cols / cols, i // cols / filas, 1 / cols, 1 / filas))
                                            for i in range(n)])


def aula():
    """Para el proyector: lo llena la ventana (Maestros.qml, paraElAula). El QR va en el recuadro del dibujo."""
    return P.escena("Pantalla del aula", [
        P.fuente("ba_grafico", "Pantalla del aula", (0, 0, 1, 1), {"grafico": "pantalla-aula", "ancho": 1920, "alto": 1080, "alAbrir": True, "bucle": False,
                                                                   "valores": {"qr": "si"}}),
        P.fuente("ba_qr", "QR de la clase", (1390 / 1920, 270 / 1080, 410 / 1920, 410 / 1080), {"qr": "aparato:publico", "fondo": True, "tamano": 720})])


def espera():
    return P.escena("Espera", [P.fondo(), P.grafico("Placa de espera", "espera", al_abrir=True,
                                                    valores={"titulo": "La clase ya empieza", "bajada": "Prepará la carpeta"})])


def cierre():
    return P.escena("Cierre", [P.fondo(), P.grafico("Placa de cierre", "cierre", al_abrir=True, valores={
        "titulo": "Hasta la próxima", "bajada": "Los materiales y la tarea están en la página de la clase"})])


# Cuántos entran desde su casa a la vez (guests.count; sin esto son 2): un curso entero. Cambia en caliente desde
# «¿Está todo listo?». La clase grabada no tiene alumnos adentro.
CUPO = {"clase-hibrida": 30, "taller": 30, "webinar": 30, "clase-grabada": 2}
# La página de la clase: desde ahí se contesta y se pregunta (evento.json → preguntas) y se entra (invitados).
CON_ALUMNOS = {"clase-hibrida", "taller", "webinar"}

# {escenario: (nombre del evento, la escena del docente, las escenas, [(tema, minutos)])}. La clase arranca en la del
# docente; pasar de tema no cambia la escena: con la lámina puesta, el tema siguiente sigue en la lámina.
CLASES = {
    "clase-hibrida": lambda: ([espera(), yo(), lamina(), yo("Pizarrón"), pantalla(), pregunta(), todos(4), aula(), cierre()], "Yo",
                              [("Repaso", 5), ("Tema 1", 15), ("Tema 2", 15), ("Preguntas", 5)]),
    "clase-grabada": lambda: ([yo(), lamina(), yo("Pizarrón"), pantalla(), cierre()], "Yo",
                              [("Presentación", 1), ("Tema 1", 8), ("Tema 2", 8), ("Cierre y tarea", 2)]),
    "taller": lambda: ([espera(), yo("Mesa de trabajo"), lamina(), todos(6), pregunta(), aula(), cierre()], "Mesa de trabajo",
                       [("Presentación", 10), ("Demostración", 15), ("A practicar", 25), ("Puesta en común", 10)]),
    "webinar": lambda: ([espera(), yo(), lamina(), pantalla(), pregunta(), aula(), cierre()], "Yo",
                        [("Presentación", 5), ("Tema 1", 25), ("Preguntas", 15)]),
}


def escribir(ruta, dato):
    ruta.parent.mkdir(parents=True, exist_ok=True)
    ruta.write_text(json.dumps(dato, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")


def main():
    shutil.rmtree(DESTINO, ignore_errors=True)
    for idioma in ("es", "en"):
        P.IDIOMA = idioma
        P.TEXTOS = INGLES if idioma == "en" else {}
        for meta in P.indice_de(idioma):
            if meta["id"] not in CLASES:
                continue
            P.EST = P.ESTILOS[meta["id"]]
            P.ESCENARIO = meta["id"]
            P.PROPIOS = dict(P.GRAFICOS_BASE)
            P._n[0] = 0
            escenas, primera, temas = CLASES[meta["id"]]()
            fabrica = RAIZ / "assets/demo" / idioma / meta["titulo"]
            evento = next((fabrica / "Eventos").iterdir())
            dest = DESTINO / idioma / meta["titulo"]
            escribir(dest / "Config/app.json", {"scenes": escenas, "currentScene": P.T(primera), "guests": {"count": CUPO[meta["id"]]}})
            bloques = [P.bloque(t, [P.c_escena(primera, seg=m * 60) if i == 0 else P.c_nota(t, m * 60)]) for i, (t, m) in enumerate(temas)]
            guion = json.loads((evento / "evento.json").read_text(encoding="utf-8"))
            usa = meta["id"] in CON_ALUMNOS
            escribir(dest / "Eventos" / evento.name / "evento.json", dict(guion, nota="", bloques=bloques, invitados=usa, preguntas=usa))
            escribir(dest / "Eventos" / evento.name / "padron.json", {"gente": []})
            print(idioma, meta["titulo"], [e["name"] for e in escenas])
    if P.FALTAN:
        raise SystemExit("sin traducir: %s" % sorted(P.FALTAN))


if __name__ == "__main__":
    main()
