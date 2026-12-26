"""El programa del congreso en la imagen: a pantalla entera y como franja de «ahora y después».

Los datos los escribe la agenda (oficio/Agenda.cpp, `rotulos`) cada vez que cambia algo: acá no se
carga ni se consulta nada. Son los mismos que muestra la página del evento.
"""
from pathlib import Path

import ba_plugin as ba

import datos_de_pantalla as dp

plugin = ba.Plugin()
AQUI = Path(__file__).parent
EJEMPLO = "09:00 | Apertura | Ana Prado | ahora\n09:15 | Título de la charla | Quién habla |\n10:00 | Café | | pausa"
ASPECTO = [
    {"clave": "tema", "titulo": "Tema", "tipo": "texto", "porDefecto": "escenario",
     "ayuda": "escenario, auditorio, neon o papel. La agenda pone el elegido en la ventana."},
    {"clave": "destacado", "titulo": "Color destacado", "tipo": "texto", "porDefecto": "", "ayuda": "Como #ff8261. Vacío, el del tema."},
    {"clave": "fondo", "titulo": "Color de fondo", "tipo": "texto", "porDefecto": "", "ayuda": "Como #05262c. Vacío, el del tema."},
]


@plugin.grafico(
    "programa", titulo="Programa del día / Today's programme", ancho=1920, alto=1080, duracion_ms=1000, cambio={"duracion": 300},
    descripcion="Lo que está pasando y lo que sigue, con la hora corregida si hay atraso.",
    parametros=[
        {"clave": "titulo", "titulo": "Título", "tipo": "texto", "porDefecto": "Programa"},
        {"clave": "programa", "titulo": "Programa", "tipo": "texto", "porDefecto": EJEMPLO,
         "ayuda": "Una charla por línea: hora | título | quién habla | ahora, pausa o cancelada. Lo escribe la agenda."},
        {"clave": "cuantas", "titulo": "Cuántas se ven", "tipo": "numero", "porDefecto": 7, "minimo": 2, "maximo": 10},
        {"clave": "evento", "titulo": "Evento y día", "tipo": "texto", "porDefecto": "", "ayuda": "Va arriba, chico. Lo escribe la agenda."},
        {"clave": "mas", "titulo": "Cuando no entran todas", "tipo": "texto", "porDefecto": "+%1"},
        {"clave": "apoyo", "titulo": "Encima de los logos", "tipo": "texto", "porDefecto": ""},
        {"clave": "logos", "titulo": "Logos", "tipo": "texto", "porDefecto": "", "ayuda": "Un archivo por línea. Los escribe la agenda."}, *ASPECTO])
def programa(valores):
    todos, n = dp.renglones(valores.get("programa")), dp.cuantos(valores)
    return {"qml": dp.armar((AQUI / "programa.qml").read_text("utf-8"), {
        "titulo": str(valores.get("titulo") or ""), "renglones": todos[:n], "faltan": max(0, len(todos) - n),
        "evento": str(valores.get("evento") or ""), "mas": str(valores.get("mas") or "+%1"), "apoyo": str(valores.get("apoyo") or ""), "logos": dp.logos(valores.get("logos")),
        "colores": dp.colores(valores)})}


@plugin.grafico(
    "ahora", titulo="Ahora y después / Now and next", ancho=1700, alto=190, duracion_ms=700, cambio={"duracion": 300},
    descripcion="Una franja con la charla en curso y la que sigue.",
    parametros=[
        {"clave": "ahora", "titulo": "Ahora", "tipo": "texto", "porDefecto": "Ahora | Apertura | Ana Prado", "ayuda": "rótulo | título | quién habla. Lo escribe la agenda."},
        {"clave": "despues", "titulo": "Después", "tipo": "texto", "porDefecto": "09:15 | Título de la charla | Quién habla"}, *ASPECTO])
def ahora(valores):
    partes = [{"rotulo": r["hora"], "titulo": r["titulo"], "quien": r["quien"]} for k in ("ahora", "despues") for r in dp.renglones(valores.get(k))[:1]]
    return {"qml": dp.armar((AQUI / "ahora.qml").read_text("utf-8"), {"partes": partes, "colores": dp.colores(valores)})}


@plugin.grafico(
    "auspiciantes", titulo="Auspiciantes / Sponsors", ancho=1920, alto=1080, duracion_ms=700, cambio={"duracion": 300},
    descripcion="Los logos de los auspiciantes a pantalla entera.",
    parametros=[
        {"clave": "titulo", "titulo": "Título", "tipo": "texto", "porDefecto": "Con el apoyo de"},
        {"clave": "logos", "titulo": "Logos", "tipo": "texto", "porDefecto": "", "ayuda": "Un archivo por línea. Los escribe la agenda."},
        {"clave": "nombres", "titulo": "Nombres", "tipo": "texto", "porDefecto": "", "ayuda": "Uno por línea: los que todavía no tienen logo."}, *ASPECTO])
def auspiciantes(valores):
    nombres = [n.strip() for n in str(valores.get("nombres") or "").splitlines() if n.strip()]
    return {"qml": dp.armar((AQUI / "auspiciantes.qml").read_text("utf-8"), {
        "titulo": str(valores.get("titulo") or ""), "logos": dp.logos(valores.get("logos"), 12), "nombres": nombres[:12], "colores": dp.colores(valores)})}


def _escenas() -> list:
    r = plugin.llamar("scene_list")
    lista = r.get("scenes") or r.get("escenas") or [] if isinstance(r, dict) else []
    return [e.get("name") or e.get("nombre") if isinstance(e, dict) else e for e in lista]


@plugin.control("escena_programa", "Crea una escena con el programa del día a pantalla entera. No la pone al aire.",
                {"nombre": {"type": "string", "description": "cómo se llama la escena"}})
def escena_programa(args):
    nombre = str(args.get("nombre") or "Programa")
    if nombre in _escenas():
        return {"escena": nombre, "ya_estaba": True}
    plugin.llamar("scene_define", {"name": nombre, "sources": [
        {"type": "ba_grafico", "name": nombre + " 1", "layout": "full",
         "settings": {"grafico": f"plugin-{plugin.id}-programa", "ancho": 1920, "alto": 1080}}]})
    return {"escena": nombre, "ya_estaba": False}


@plugin.control("sumar_ahora", "Suma la franja «ahora y después» abajo de una escena. Si esa escena está al aire, se ve.",
                {"escena": {"type": "string"}, "nombre": {"type": "string", "description": "cómo se llama la franja"}})
def sumar_ahora(args):
    escena = str(args.get("escena") or "")
    if not escena:
        raise ValueError("falta la escena")
    plugin.llamar("crear_fuente", {"scene": escena, "type": "ba_grafico", "name": str(args.get("nombre") or "Ahora y después"),
                                   "settings": {"grafico": f"plugin-{plugin.id}-ahora", "ancho": 1700, "alto": 190},
                                   "layout": {"x": 110 / 1920, "y": 850 / 1080, "w": 1700 / 1920, "h": 190 / 1080}})
    return {"escena": escena}


plugin.correr()
