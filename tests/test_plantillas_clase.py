"""Las plantillas de OurClass (versiones/maestros/plantillas): se instalan encima de las de assets/demo, así que
cada archivo tiene que caer en una plantilla que existe; y las escenas que nombran los temas tienen que estar."""
import json
import re

PROPIAS = "versiones/maestros/plantillas"


def test_caen_en_una_plantilla_que_existe(repo_root):
    archivos = [p for p in (repo_root / PROPIAS).rglob("*") if p.is_file()]
    assert len(archivos) == 24  # tres por plantilla, cuatro plantillas, dos idiomas
    for p in archivos:
        base = repo_root / "assets/demo" / p.relative_to(repo_root / PROPIAS)
        assert base.parent.is_dir(), base
        if p.name != "padron.json":
            assert base.is_file(), base


def test_escenas_temas_y_lista(repo_root):
    ventana = (repo_root / "src/app/qml/interfaces/Maestros.qml").read_text(encoding="utf-8")
    listo = (repo_root / "src/app/qml/interfaces/trabajo/ClaseListo.qml").read_text(encoding="utf-8")
    sin_escribir = re.search(r"const sinEscribir = /(.*?)/", listo)[1]
    for d in [x for i in ("es", "en") for x in (repo_root / PROPIAS / i).iterdir()]:
        app = json.loads((d / "Config/app.json").read_text(encoding="utf-8"))
        escenas = {e["name"]: e["sources"] for e in app["scenes"]}
        assert app["currentScene"] in escenas
        evento = next((d / "Eventos").iterdir())
        assert json.loads((evento / "padron.json").read_text(encoding="utf-8")) == {"gente": []}
        bloques = json.loads((evento / "evento.json").read_text(encoding="utf-8"))["bloques"]
        # Un toque, un tema: cada uno tiene un solo paso y nada más que el primero cambia la escena.
        assert [[c["tipo"] for c in b["cues"]] for b in bloques] == [["escena"]] + [["nota"]] * (len(bloques) - 1)
        assert bloques[0]["cues"][0]["datos"]["escena"] == app["currentScene"]
        assert any(re.search(sin_escribir, b["nombre"]) for b in bloques) or "aller" in d.name or "shop" in d.name
        assert "‹" not in json.dumps([app, bloques], ensure_ascii=False)
        for fuente in (f for fs in escenas.values() for f in fs if f["settings"].get("grafico") == "pantalla-aula"):
            assert '"pantalla-aula"' in ventana and fuente["settings"]["valores"] == {"qr": "si"}


def test_el_que_pregunta_la_pagina_y_el_cupo(repo_root):
    """El alumno con la palabra está en el lugar del orador (BA.Guest.1), no en BA.Remoto, que es de las asambleas;
    desde la página se contesta y se pregunta sin tocar «Avanzado…»; y entra un curso entero, no dos."""
    for d in [x for i in ("es", "en") for x in (repo_root / PROPIAS / i).iterdir()]:
        app = json.loads((d / "Config/app.json").read_text(encoding="utf-8"))
        tuberias = [f["settings"].get("pipeline", "") for e in app["scenes"] for f in e["sources"]]
        assert not any("BA.Remoto" in t for t in tuberias), d.name
        evento = json.loads((next((d / "Eventos").iterdir()) / "evento.json").read_text(encoding="utf-8"))
        pregunta = [e for e in app["scenes"] if e["name"] in ("El que pregunta", "Who is asking")]
        if d.name in ("Clase grabada", "Recorded class"):
            assert not pregunta and evento["preguntas"] is False
            continue
        assert ["bavideoanillo canal=BA.Guest.1"] == [f["settings"]["pipeline"] for f in pregunta[0]["sources"] if f["settings"].get("pipeline")]
        assert evento["preguntas"] is True and evento["invitados"] is True, d.name
        assert app["guests"]["count"] >= 30, d.name


def test_ninguna_plantilla_trae_una_clave_dos_veces(repo_root):
    """Dos generadores escriben el cupo: al juntar ramas quedaba el de cada uno, y vale el que lea primero o último."""
    def sin_repetir(pares):
        claves = [k for k, _ in pares]
        assert len(claves) == len(set(claves)), f"{archivo}: {claves}"
        return dict(pares)
    for archivo in [*repo_root.glob("versiones/*/plantillas/*/*/Config/*.json"), *repo_root.glob("assets/demo/*/*/Config/*.json")]:
        json.loads(archivo.read_text(encoding="utf-8"), object_pairs_hook=sin_repetir)
