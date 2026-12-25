#!/usr/bin/env python3
"""Publica un release 2.1.0 a partir de instaladores ya armados.

  publicar.py preparar <repo>            crea el borrador con sus notas
  publicar.py subir <repo> <archivo>     compara el sha256 y lo sube con su .sha256
  publicar.py publicar <repo>            comprueba los cuatro archivos y publica
  publicar.py estado                     muestra los once

<repo> es ourclass, oursigns, ... o broadcast-appliance. Se puede repetir:
lo que ya está bien subido se saltea. Nunca toca otro tag.
"""
import hashlib, json, os, subprocess, sys, tempfile

BASE = "f0122b733edacca9a97aac18319d64ed9464b9d8"
MAC = f"/Users/usuario/Proyectos/ba-derivados/dist/final-{BASE}"
# Windows: diez de 8c11b84 y OurClass de f0122b7.
WINDOWS = {
    "BroadcastAppliance": "9941ebef232a4eab9fe657c3632a432980497ad2967238c7f4a4a8a32fbf433b",
    "OurAssembly": "944fb0b8ebc88203456b1f888dfca06bcea3914864fd13a81dfd119d196f6943",
    "OurCeremony": "67a364033fa6465a687a7bfcb65dd53f6770ad70e5eea8c329db228e767db028",
    "OurClass": "b46d57fb113490941e3fbc656d501d04655b63f073a77e8faa20c9b3feafeb6b",
    "OurCouncil": "a85a2e57e7a96171e320555153f390290fdfdd30da1aef390979294be1e3879c",
    "OurMatch": "34d533d56b06e95cab17935b2b7b03045af16f4dcd92178b0e752677314b9e17",
    "OurMeet": "6b8650b986fe098768a9338286537e3cec638ec7e383d15f8eca48b293d6d244",
    "OurShow": "bc74ede5c86f168f67172243bd01285beeed4ee1c1412d402448418a20f9b606",
    "OurSigns": "748b12114d6e136ca5dc725ec139435cd76ef99209e384d8e47adea5151c0741",
    "OurSummit": "3646918b8e9888d50506b5c138feee8475378a60994a564e0acc266859c6f139",
    "OurWorship": "5cfcac8655fdb5b2f48ceceb1a8da938bb21f2b32b098f68681e139384b27750",
}
AQUI = os.path.dirname(os.path.abspath(__file__))


def morir(t):
    sys.exit("ERROR: " + t)


def gh(*a, entrada=None):
    r = subprocess.run(["gh", *a], input=entrada, capture_output=True, text=True)
    if r.returncode:
        morir(f"gh {' '.join(a)}: {r.stderr.strip()} {r.stdout.strip()[:300]}")
    return r.stdout


def datos(repo):
    if repo == "broadcast-appliance":
        return "blairq/broadcast-appliance", "BroadcastAppliance", "v2.1.0-f0122b7", "Broadcast Appliance v2.1.0-f0122b7"
    for n in WINDOWS:
        if n.lower() == repo and n != "BroadcastAppliance":
            return f"broadcast-appliance/{repo}", n, "v2.1.0", f"{n} 2.1.0"
    morir(f"no conozco {repo}")


def buscar(slug, tag):
    rs = json.loads(gh("api", f"repos/{slug}/releases?per_page=100"))
    rs = [r for r in rs if r["tag_name"] == tag]
    if len(rs) > 1:
        morir(f"{slug} tiene {len(rs)} releases {tag}")
    return rs[0] if rs else None


def sha(ruta):
    h = hashlib.sha256()
    with open(ruta, "rb") as f:
        for b in iter(lambda: f.read(1 << 22), b""):
            h.update(b)
    return h.hexdigest()


def esperados(nombre):
    """{archivo: sha256} de los dos instaladores."""
    dmg = f"{nombre}-2.1.0-macos-arm64.dmg"
    sumas = {}
    with open(os.path.join(MAC, "SHA256SUMS.txt"), encoding="utf-8") as f:
        for l in f:
            p = l.split()
            if len(p) >= 2:
                sumas[os.path.basename(p[-1].lstrip("*"))] = p[0].lower()
    if dmg not in sumas:
        morir(f"SHA256SUMS.txt no tiene {dmg}; tiene {sorted(sumas)}")
    return {dmg: sumas[dmg], f"{nombre}-2.1.0-windows-x64.zip": WINDOWS[nombre]}


def linea(archivo, suma):
    return f"{suma}  {archivo}\n"


def faltan(rel, nombre):
    """Lo que falta o quedó distinto en GitHub, y lo que sobra."""
    quiero = {}
    for a, s in esperados(nombre).items():
        quiero[a] = s
        quiero[a + ".sha256"] = hashlib.sha256(linea(a, s).encode()).hexdigest()
    hay = {x["name"]: x for x in rel["assets"]}
    mal = [a for a, s in quiero.items()
           if a not in hay or hay[a]["state"] != "uploaded" or hay[a].get("digest") != "sha256:" + s]
    return mal, sorted(set(hay) - set(quiero))


def main():
    if len(sys.argv) < 2:
        morir(__doc__)
    orden = sys.argv[1]
    if gh("api", "user", "--jq", ".login").strip() != "blairq":
        morir("gh no está con la cuenta blairq")
    if orden == "estado":
        for repo in ["broadcast-appliance"] + sorted(n.lower() for n in WINDOWS if n != "BroadcastAppliance"):
            slug, nombre, tag, _ = datos(repo)
            r = buscar(slug, tag)
            print(slug, tag, "no existe" if not r else ("borrador" if r["draft"] else "publicado"),
                  "" if not r else f"faltan/sobran: {faltan(r, nombre)}", flush=True)
        return
    if len(sys.argv) < 3:
        morir(__doc__)
    slug, nombre, tag, titulo = datos(sys.argv[2])
    rel = buscar(slug, tag)
    if orden == "preparar":
        if rel:
            print("ya existe", rel["html_url"], "borrador" if rel["draft"] else "publicado")
            return
        with open(os.path.join(AQUI, "notas", sys.argv[2] + ".md"), encoding="utf-8") as f:
            notas = f.read()
        destino = BASE if slug.startswith("blairq/") else gh("api", f"repos/{slug}/commits/main", "--jq", ".sha").strip()
        r = json.loads(gh("api", "-X", "POST", f"repos/{slug}/releases", "--input", "-", entrada=json.dumps(
            dict(tag_name=tag, target_commitish=destino, name=titulo, body=notas, draft=True))))
        print("borrador", r["html_url"], "por", r["author"]["login"])
        return
    if not rel:
        morir("primero: preparar")
    if orden == "subir":
        if not rel["draft"]:
            morir("ya está publicado: no se toca")
        ruta = sys.argv[3]
        arch = os.path.basename(ruta)
        q = esperados(nombre)
        if arch not in q:
            morir(f"{arch} no es de {nombre}")
        if sha(ruta) != q[arch]:
            morir(f"{arch}: el sha256 no es el esperado, NO se sube")
        mal, _ = faltan(rel, nombre)
        if arch not in mal and arch + ".sha256" not in mal:
            print("ya estaba bien", arch)
            return
        with tempfile.TemporaryDirectory() as d:
            s = os.path.join(d, arch + ".sha256")
            with open(s, "w", newline="\n") as f:
                f.write(linea(arch, q[arch]))
            gh("release", "upload", tag, ruta, s, "--repo", slug, "--clobber")
        mal, _ = faltan(buscar(slug, tag), nombre)
        if arch in mal or arch + ".sha256" in mal:
            morir(f"{arch} quedó distinto en GitHub")
        print("subido y comprobado", arch)
    elif orden == "publicar":
        mal, sobra = faltan(rel, nombre)
        if mal or sobra:
            morir(f"no se publica. Faltan o están mal: {mal}. Sobran: {sobra}")
        if rel["draft"]:
            gh("api", "-X", "PATCH", f"repos/{slug}/releases/{rel['id']}", "-F", "draft=false", "-F", "prerelease=false", "-f", "make_latest=true")
        rel = buscar(slug, tag)
        ultimo = json.loads(gh("api", f"repos/{slug}/releases/latest"))["tag_name"]
        print("publicado", rel["html_url"], "borrador:", rel["draft"], "latest:", ultimo)
    else:
        morir(__doc__)


if __name__ == "__main__":
    main()
