#!/usr/bin/env python3
"""Registro y vigilante de trabajos largos (tests, compilaciones, mediciones).

Cada trabajo corre bajo un vigilante propio, separado de la terminal, que:
  - espera el turno de las máquinas que usa (una medición las quiere para ella sola, y va al final de la fila);
  - guarda la salida y anota si avanza (salida nueva o CPU);
  - si se cuelga, guarda un volcado de pilas y lo reinicia o lo para según su política;
  - lo para si pasa su tiempo máximo.
En la M1 además toma y suelta el turno del árbitro (~/.claude/arbitro), así se respeta
con quien pide turnos a mano: quien usa este script no tiene que pedirlo aparte.
Solo toca procesos que lanzó él mismo, o adoptados con --permitir-parar.

  trabajos.py correr --nombre "Tests del motor" --hilo derivados --maquina m1 --tipo test -- ctest ...
  trabajos.py listar | ver ID | parar ID | reiniciar ID
  trabajos.py reservar --maquina notebook --maquina m1 --hilo eventos --nombre "Tres cámaras" --minutos 90
  trabajos.py liberar ID
  trabajos.py adoptar --pid 123 --nombre ... --hilo ... --maquina m1 [--log archivo]

Solo biblioteca estándar. El estado vive en ~/.ba-trabajos (o $BA_TRABAJOS).
"""
import argparse
import contextlib
import fcntl
import json
import os
import re
import secrets
import signal
import subprocess
import sys
import time
from pathlib import Path

BASE = Path(os.environ.get("BA_TRABAJOS", Path.home() / ".ba-trabajos"))
FICHAS, LOGS = BASE / "fichas", BASE / "logs"
PASO = float(os.environ.get("BA_TRABAJOS_PASO", "5"))
ACTIVOS = ("esperando", "corriendo")
DIAS_GUARDADOS = 14
TURNO = Path(os.environ.get("BA_TURNO", Path.home() / ".claude/arbitro/bin/turno"))
# Trabajos no exclusivos que pueden compartir cada máquina.
CUPO = {"m1": 2, "notebook": 1}
# Acá las pruebas livianas (--liviano) tienen un lugar propio, además del cupo.
CON_LIVIANOS = ("notebook",)
# tipo: (minutos sin avance, minutos en total, reinicios si se cuelga, exclusivo)
TIPOS = {
    "test": (10, 90, 1, False),
    "compilacion": (15, 240, 1, False),
    "medicion": (15, 60, 0, True),
}


# --- Estado en disco -----------------------------------------------------------

def leer(id_):
    try:
        return json.loads((FICHAS / f"{id_}.json").read_text())
    except (FileNotFoundError, json.JSONDecodeError):
        return None


def guardar(t):
    destino = FICHAS / f"{t['id']}.json"
    temporal = destino.with_suffix(f".{os.getpid()}.tmp")
    temporal.write_text(json.dumps(t, ensure_ascii=False, indent=1))
    temporal.replace(destino)


@contextlib.contextmanager
def candado():
    with open(BASE / "candado", "w") as f:
        fcntl.flock(f, fcntl.LOCK_EX)
        yield


def evento(t, texto):
    t["eventos"] = (t.get("eventos") or [])[-19:] + [{"t": time.time(), "texto": texto}]


def procesos():
    """pid -> (ppid, pgid, segundos de CPU)"""
    salida = subprocess.run(["ps", "-axo", "pid=,ppid=,pgid=,time="],
                            capture_output=True, text=True).stdout
    tabla = {}
    for linea in salida.splitlines():
        c = linea.split()
        if len(c) != 4:
            continue
        dias, _, reloj = c[3].rpartition("-")
        segundos = 0.0
        for parte in reloj.split(":"):
            segundos = segundos * 60 + float(parte)
        tabla[int(c[0])] = (int(c[1]), int(c[2]), segundos + 86400 * int(dias or 0))
    return tabla


def familia(raiz, tabla, grupo):
    """El proceso, sus descendientes y, si el grupo es nuestro, todo el grupo."""
    dentro = {p for p, d in tabla.items() if p == raiz or (grupo and d[1] == raiz)}
    while True:
        mas = {p for p, d in tabla.items() if d[0] in dentro} - dentro
        if not mas:
            return dentro
        dentro |= mas


def nacimiento(pid):
    """Identifica al proceso aunque el sistema reutilice el pid. None si no existe."""
    if not pid:
        return None
    r = subprocess.run(["ps", "-o", "stat=,lstart=", "-p", str(pid)],
                       capture_output=True, text=True, env={**os.environ, "LC_ALL": "C"})
    estado, _, desde = r.stdout.strip().partition(" ")
    return desde.strip() if desde and not estado.startswith("Z") else None


def vive(pid, desde):
    return bool(desde) and nacimiento(pid) == desde


def todos():
    """Fichas al día: marca lo que quedó sin vigilante y lo que ya venció."""
    lista = []
    for f in FICHAS.glob("*.json"):
        t = leer(f.stem)
        if not t:
            continue
        if t["estado"] in ACTIVOS:
            if t["tipo"] == "reserva" and t["estado"] == "corriendo":
                if time.time() > t["vence"]:
                    t.update(estado="terminado", fin=t["vence"], nota="La reserva venció")
                    soltar_arbitro(t)
                    guardar(t)
            elif not vive(t.get("vigilante"), t.get("vigilante_desde")):
                if time.time() - t["creado"] > 10:  # recién creada: el vigilante está arrancando
                    if vive(t.get("pid"), t.get("pid_desde")):
                        t["nota"] = "Sigue corriendo, pero quedó sin vigilante"
                    else:
                        t.update(estado="perdido", fin=t.get("latido") or t["creado"],
                                 nota="Se cortó junto con su vigilante (¿se reinició la máquina?)")
                        soltar_arbitro(t)
                        guardar(t)
        lista.append(t)
    return sorted(lista, key=lambda t: t["orden"])


# --- Turnos ----------------------------------------------------------------------

def turno_en_fila(t):
    """Las reservas primero; lo que quiere la máquina para él solo, cuando no queda otra cosa en fila."""
    return (0 if t["tipo"] == "reserva" else 2 if t["exclusivo"] else 1, t["orden"])


def pendientes(t, lista):
    """De los trabajos que `t` tiene que esperar (--despues-de), los que no terminaron bien."""
    return [o for o in lista if o["id"] in (t.get("despues_de") or []) and o["estado"] != "terminado"]


def frenado_por_reserva(o, lista):
    return any(r["tipo"] == "reserva" and r["estado"] == "corriendo" and r["hilo"] != o["hilo"]
               and set(r["maquinas"]) & set(o["maquinas"]) for r in lista)


def misma_carpeta(a, b):
    return bool(set(a.get("usa") or []) & set(b.get("usa") or []))


def frenado_por_carpeta(o, lista):
    return any(x["id"] != o["id"] and x["estado"] in ACTIVOS and misma_carpeta(x, o)
               and (x["estado"] == "corriendo" or turno_en_fila(x) < turno_en_fila(o)) for x in lista)


def estorban(t, lista):
    """Trabajos que impiden que `t` arranque ahora."""
    culpables, juntos = {}, {}
    for o in lista:
        if o["id"] == t["id"] or o["estado"] not in ACTIVOS:
            continue
        comunes = set(o["maquinas"]) & set(t["maquinas"])
        if not comunes:
            continue
        # A quien espera detrás, o todavía no puede arrancar por otra cosa, no se le guarda el lugar.
        if o["estado"] == "esperando" and (turno_en_fila(o) > turno_en_fila(t) or frenado_por_reserva(o, lista)
                                           or pendientes(o, lista)):
            continue
        if "reserva" in (o["tipo"], t["tipo"]):
            # La reserva guarda la máquina para su hilo, no contra él.
            if o["hilo"] != t["hilo"]:
                culpables[o["id"]] = o
        elif o["exclusivo"] or t["exclusivo"] or misma_carpeta(o, t):
            culpables[o["id"]] = o
        elif o["estado"] == "corriendo" or not frenado_por_carpeta(o, lista):
            for m in comunes:
                if m in CON_LIVIANOS and bool(o.get("liviano")) != bool(t.get("liviano")):
                    continue
                juntos.setdefault(m, []).append(o)
    for m, otros in juntos.items():
        if len(otros) >= CUPO.get(m, 1):
            culpables.update({o["id"]: o for o in otros})
    return list(culpables.values())


# --- Árbitro de la M1 --------------------------------------------------------------

def turno(*args):
    r = subprocess.run([str(TURNO), *args], capture_output=True, text=True, stdin=subprocess.DEVNULL, timeout=30)
    return r.returncode == 0, (r.stderr or r.stdout).strip()


def tomar_arbitro(t, lista):
    """None si el turno de la M1 es nuestro o no hace falta; si no, por qué hay que esperar."""
    if "m1" not in t["maquinas"] or not TURNO.exists():
        return None
    if any(r["tipo"] == "reserva" and r["estado"] == "corriendo" and r["hilo"] == t["hilo"]
           and r["id"] != t["id"] and r.get("arbitro") and "m1" in r["maquinas"] for r in lista):
        return None  # lo cubre el uso total que ya tiene su reserva
    nombre = t.get("turno_como") or f"trabajo-{t['id']}"
    if t["tipo"] == "reserva" or t["exclusivo"]:
        # Queda anotado antes de pedirlo: si algo se corta, el pedido se retira igual.
        t["arbitro"] = ["total", nombre]
        guardar(t)
        turno("total", "pedir", nombre, re.sub(r"\s+", " ", t["nombre"]),
              str(round(t["max_min"])))
        tomado, motivo = turno("total", "esperar", nombre, "0")
        if not tomado:  # el primer llamado puede haberlo otorgado recién al final
            tomado, motivo = turno("total", "esperar", nombre, "0")
    else:
        tomado, motivo = turno("compilar", "tomar", nombre)
        if tomado:
            t["arbitro"] = ["compilar", nombre]
    return None if tomado else f"el turno de la M1 ({motivo[:120]})"


def soltar_arbitro(t):
    if not t.get("arbitro"):
        return
    clase, nombre = t.pop("arbitro")
    if clase == "total":  # el árbitro no tiene orden para retirar un pedido propio en fila
        for f in (TURNO.parent.parent / "estado" / "pedidos").glob(f"*-{nombre}"):
            if re.fullmatch(r"\d+-" + re.escape(nombre), f.name):
                f.unlink(missing_ok=True)
    turno(clase, "soltar", nombre)


# --- Vigilante -----------------------------------------------------------------

SECRETOS = [
    (re.compile(r"(rtmps?://[^/\s]+/[^/\s]+/)\S+", re.I), r"\1***"),
    (re.compile(r"(://)[^/\s@]+@"), r"\1***@"),
    (re.compile(r"((?:key|token|clave|secret|passw(?:or)?d|passphrase|streamid)\w*[\"']?\s*[=:]\s*)\S+", re.I), r"\1***"),
]


def sin_secretos(texto):
    for patron, cambio in SECRETOS:
        texto = patron.sub(cambio, texto)
    return texto


def mirar_salida(log):
    """(última línea, porcentaje si la salida lo dice)"""
    try:
        with open(log, "rb") as f:
            f.seek(0, os.SEEK_END)
            f.seek(max(0, f.tell() - 8192))
            cola = f.read().decode("utf-8", "replace")
    except FileNotFoundError:
        return "", None
    cola = re.sub(r"\x1b\[[0-9;?]*[A-Za-z]", "", cola)
    lineas = [x.strip() for x in re.split(r"[\r\n]+", cola) if x.strip()]
    avance = None
    for linea in reversed(lineas):
        m = re.search(r"\[\s*(\d+)/(\d+)\]", linea) or re.match(r"(\d+)/(\d+)\s+Test\b", linea)
        if m and int(m[2]):
            avance = min(100, round(100 * int(m[1]) / int(m[2])))
        else:
            m = re.search(r"\[\s*(\d{1,3})%\]", linea)
            avance = min(100, int(m[1])) if m else None
        if avance is not None:
            break
    return sin_secretos(lineas[-1])[:300] if lineas else "", avance


def volcar_pilas(t, pids):
    """En macOS, deja las pilas de lo que se colgó antes de matarlo."""
    if not Path("/usr/bin/sample").exists():
        return
    for pid in sorted(pids)[-3:]:
        with contextlib.suppress(subprocess.TimeoutExpired):
            subprocess.run(["/usr/bin/sample", str(pid), "2", "-file",
                            str(LOGS / f"{t['id']}.pilas-{pid}.txt")],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=30)


def matar(t, proceso):
    """Termina el trabajo y sus descendientes; después corre --al-parar."""
    raiz, propio = t["pid"], proceso is not None
    # Se sigue a cada uno por pid y nacimiento: un hijo puede sobrevivir a la raíz.
    quedan = {}
    if propio or vive(raiz, t["pid_desde"]):
        quedan = {p: nacimiento(p) for p in familia(raiz, procesos(), propio)}
    for señal, espera in ((signal.SIGTERM, 15), (signal.SIGKILL, 5)):
        for pid in quedan:
            with contextlib.suppress(ProcessLookupError, PermissionError):
                os.kill(pid, señal)
        limite = time.time() + espera
        while quedan and time.time() < limite:
            if propio:
                proceso.poll()
            quedan = {p: d for p, d in quedan.items() if vive(p, d)}
            time.sleep(0.2)
    if t.get("al_parar"):
        with open(t["log"], "ab") as log, contextlib.suppress(subprocess.TimeoutExpired):
            subprocess.run(t["al_parar"], shell=True, cwd=t["cwd"], stdin=subprocess.DEVNULL,
                           stdout=log, stderr=log, timeout=60)


def tomar_orden(t):
    f = FICHAS / f"{t['id']}.orden"
    with contextlib.suppress(FileNotFoundError):
        orden = f.read_text()
        f.unlink()
        return orden
    return None


def esperar_turno(t):
    """True cuando le toca; False si lo pararon mientras esperaba."""
    while True:
        if tomar_orden(t) == "parar":
            soltar_arbitro(t)
            t.update(estado="parado", fin=time.time(), nota="Parado antes de empezar", espera_a=[])
            guardar(t)
            return False
        with candado():
            lista = todos()
            faltan = pendientes(t, lista)
            rotos = [o["nombre"] for o in faltan if o["estado"] not in ACTIVOS]
            if rotos:
                soltar_arbitro(t)
                t.update(estado="parado", fin=time.time(), espera_a=[],
                         nota="No corrió: no terminó bien " + ", ".join(rotos))
                guardar(t)
                return False
            culpables = [o["nombre"] for o in faltan] or [o["nombre"] for o in estorban(t, lista)]
            if not culpables and (motivo := tomar_arbitro(t, lista)):
                culpables = [motivo]
            t["espera_a"] = culpables
            t["latido"] = time.time()
            if not culpables:
                t.update(estado="corriendo", inicio=time.time())
            guardar(t)
        if not culpables:
            return True
        time.sleep(PASO)


def una_vuelta(t):
    """Corre (o sigue, si es adoptado) el trabajo hasta que termina. Devuelve el motivo."""
    proceso = None
    if not t["adoptado"]:
        with open(t["log"], "ab") as log:
            log.write(f"\n=== intento {t['intento']} · {time.strftime('%F %T')} ===\n".encode())
            log.flush()
            try:
                proceso = subprocess.Popen(t["cmd"], cwd=t["cwd"], stdin=subprocess.DEVNULL, stdout=log,
                                           stderr=subprocess.STDOUT, start_new_session=True,
                                           env={**os.environ, "PYTHONUNBUFFERED": "1", "BA_TRABAJO": t["id"]})
            except OSError as e:
                log.write(f"{e}\n".encode())
                t.update(codigo=127, ultima_linea=str(e))
                return "termino"
        t.update(pid=proceso.pid, pid_desde=nacimiento(proceso.pid))
    comienzo = ultima_salida = ultimo_avance = time.time()
    tamaño, cpu_antes, cpu_marca, momento = -1, None, 0.0, time.time()
    while True:
        orden = tomar_orden(t)
        if orden:
            matar(t, proceso)
            return orden
        ahora = time.time()
        with contextlib.suppress(FileNotFoundError, TypeError):
            nuevo = os.stat(t["log"]).st_size
            if nuevo != tamaño:
                tamaño, ultima_salida, ultimo_avance = nuevo, ahora, ahora
        tabla = procesos()
        pids = familia(t["pid"], tabla, proceso is not None)
        cpu = sum(tabla[p][2] for p in pids)
        if cpu_antes is not None:
            t["cpu"] = round(100 * max(0, cpu - cpu_antes) / max(ahora - momento, 0.1))
        cpu_antes, momento = cpu, ahora
        # Cuenta como avance usar CPU de verdad: 1 % sostenido desde la última marca.
        if cpu - cpu_marca > max(1.0, 0.01 * (ahora - ultimo_avance)) or cpu < cpu_marca:
            cpu_marca, ultimo_avance = cpu, ahora
        if t["log"]:
            t["ultima_linea"], t["avance"] = mirar_salida(t["log"])
        t.update(ultima_salida=ultima_salida, ultimo_avance=ultimo_avance, latido=ahora)
        guardar(t)

        codigo = proceso.poll() if proceso else None
        if codigo is not None or (not proceso and not vive(t["pid"], t["pid_desde"])):
            t["codigo"] = codigo
            return "termino"
        # Sin salida ni CPU, o girando en vacío (CPU pero sin salida) tres veces más.
        limite = 60 * t["sin_avance_min"]
        if ahora - ultimo_avance > limite or (t["log"] and ahora - ultima_salida > 3 * limite):
            if not t["puede_parar"]:
                t["nota"] = "Parece colgado; es adoptado y no tengo permiso para pararlo"
            else:
                volcar_pilas(t, pids)
                matar(t, proceso)
                return "colgado"
        elif not t["puede_parar"]:
            t["nota"] = ""
        if ahora - comienzo > 60 * t["max_min"] and t["puede_parar"]:
            matar(t, proceso)
            return "vencido"
        time.sleep(PASO)


def vigilar(id_):
    t = leer(id_)
    with candado():
        t.update(vigilante=os.getpid(), vigilante_desde=nacimiento(os.getpid()))
        guardar(t)
    if t["adoptado"]:
        t.update(estado="corriendo", inicio=time.time())
    elif not esperar_turno(t):
        return
    while True:
        motivo = una_vuelta(t)
        t["cpu"] = 0
        reinicia = motivo == "reiniciar" or (motivo == "colgado" and t["reinicios"] < t["reintentos"])
        if reinicia and not t["adoptado"]:
            if motivo == "colgado":
                t["reinicios"] += 1
            evento(t, "Se colgó y lo reinicié" if motivo == "colgado" else "Reiniciado a pedido")
            t.update(intento=t["intento"] + 1, avance=None, inicio=time.time())
            continue
        if motivo == "termino":
            codigo = t["codigo"]
            t["estado"] = "fallo" if codigo else "terminado" if codigo == 0 else "termino_sin_codigo"
            if codigo == 0 and t["avance"] is not None:
                t["avance"] = 100
        else:
            t["estado"] = {"colgado": "colgado", "vencido": "vencido"}.get(motivo, "parado")
            t["nota"] = {
                "colgado": f"Se colgó: {t['sin_avance_min']} min sin avanzar. Lo paré",
                "vencido": f"Pasó su máximo de {t['max_min']} min. Lo paré",
            }.get(motivo, "Parado a pedido")
        t["fin"] = time.time()
        soltar_arbitro(t)
        evento(t, t.get("nota") or f"Terminó con código {t['codigo']}")
        guardar(t)
        return


# --- Comandos ---------------------------------------------------------------------

def ficha(a, **extra):
    id_ = time.strftime("%m%d-%H%M%S-") + secrets.token_hex(2)
    return {"id": id_, "nombre": a.nombre, "hilo": a.hilo, "maquinas": sorted(set(a.maquina)),
            "creado": time.time(), "orden": time.time_ns(), "estado": "esperando", "eventos": [],
            "nota": "", "adoptado": False, "exclusivo": False, "intento": 1, "reinicios": 0,
            "codigo": None, "avance": None, "ultima_linea": "", **extra}


def limpiar_viejos():
    for t in todos():
        if t["estado"] not in ACTIVOS and time.time() - (t.get("fin") or t["creado"]) > 86400 * DIAS_GUARDADOS:
            for f in [FICHAS / f"{t['id']}.json", *LOGS.glob(f"{t['id']}.*")]:
                f.unlink(missing_ok=True)


def lanzar_vigilante(t):
    with candado():
        guardar(t)
    with open(LOGS / f"{t['id']}.vigilante", "ab") as err:
        subprocess.Popen([sys.executable, os.path.abspath(__file__), "_vigilar", t["id"]], stdin=subprocess.DEVNULL,
                         stdout=err, stderr=err, start_new_session=True, cwd=str(BASE))


def cmd_correr(a):
    cmd = a.cmd[1:] if a.cmd[:1] == ["--"] else a.cmd
    if not cmd:
        sys.exit("Falta el comando, después de --")
    sin_avance, maximo, reintentos, exclusivo = TIPOS[a.tipo]
    limpiar_viejos()
    for id_ in a.despues_de:
        buscar(id_)
    if a.liviano and (exclusivo or a.exclusivo or a.tipo != "test"):
        sys.exit("--liviano es solo para tests que comparten la máquina")
    t = ficha(a, tipo=a.tipo, cmd=cmd, cwd=os.path.abspath(a.carpeta), puede_parar=True,
              exclusivo=exclusivo or a.exclusivo, al_parar=a.al_parar, despues_de=a.despues_de, liviano=a.liviano, usa=[os.path.realpath(os.path.expanduser(u)) for u in a.usa],
              sin_avance_min=a.sin_avance_min or sin_avance, max_min=a.max_min or maximo,
              reintentos=reintentos if a.reintentos is None else a.reintentos)
    t["log"] = str(LOGS / f"{t['id']}.log")
    lanzar_vigilante(t)
    print(t["id"], t["log"], flush=True)
    if a.esperar:
        while (t := next(x for x in todos() if x["id"] == t["id"]))["estado"] in ACTIVOS:
            time.sleep(min(PASO, 2))
        print(t["estado"], t["codigo"], t["nota"])
        sys.exit(0 if t["estado"] == "terminado" else t["codigo"] if (t["codigo"] or 0) > 0 else 1)


def cmd_adoptar(a):
    desde = nacimiento(a.pid)
    if not desde:
        sys.exit(f"No hay ningún proceso {a.pid}")
    sin_avance, maximo, _, exclusivo = TIPOS[a.tipo]
    t = ficha(a, tipo=a.tipo, cmd=None, cwd=str(BASE), adoptado=True, pid=a.pid, pid_desde=desde,
              puede_parar=a.permitir_parar, exclusivo=exclusivo, al_parar=None, reintentos=0,
              log=a.log and os.path.abspath(a.log), sin_avance_min=a.sin_avance_min or sin_avance,
              max_min=a.max_min or maximo)
    lanzar_vigilante(t)
    print(t["id"])


def cmd_reservar(a):
    yo = os.getpid()
    t = ficha(a, tipo="reserva", max_min=a.minutos, turno_como=a.turno_como,
              vigilante=yo, vigilante_desde=nacimiento(yo))
    limite = time.time() + 60 * a.esperar
    with candado():
        guardar(t)
    try:
        while True:
            with candado():
                if leer(t["id"])["estado"] not in ACTIVOS:
                    sys.exit("La reserva se retiró")
                lista = todos()
                ocupan = [f"{o['nombre']} ({o['id']})" for o in estorban(t, lista)]
                if not ocupan and (motivo := tomar_arbitro(t, lista)):
                    ocupan = [motivo]
                t.update(espera_a=ocupan, latido=time.time())
                if not ocupan:
                    t.update(estado="corriendo", inicio=time.time(), vence=time.time() + 60 * a.minutos)
                guardar(t)
            if not ocupan:
                print(t["id"])
                return
            if time.time() >= limite:
                sys.exit("Ocupada por: " + ", ".join(ocupan))
            time.sleep(PASO)
    finally:
        if t["estado"] == "esperando":  # no se consiguió: no dejar el pedido en ninguna fila
            with candado():
                soltar_arbitro(t)
                t.update(estado="parado", fin=time.time(), nota="No consiguió el turno", espera_a=[])
                guardar(t)


def buscar(id_):
    t = next((x for x in todos() if x["id"] == id_), None)
    return t or sys.exit(f"No existe el trabajo {id_}")


def cmd_liberar(a):
    with candado():
        t = buscar(a.id)
        if t["tipo"] != "reserva":
            sys.exit("No es una reserva; usá «parar»")
        if t["estado"] in ACTIVOS:
            t.update(estado="terminado", fin=time.time(), nota="Liberada")
            soltar_arbitro(t)
            guardar(t)
    print("liberada")


def cmd_orden(a):
    t = buscar(a.id)
    if t["tipo"] == "reserva":
        sys.exit("Es una reserva; usá «liberar»")
    if t["estado"] in ACTIVOS:
        if a.accion == "reiniciar" and a.detras_de:
            sys.exit("Para cambiarlo de lugar, primero paralo")
        if not t["puede_parar"]:
            sys.exit("Es un trabajo adoptado sin --permitir-parar: no lo toco")
        if a.accion == "reiniciar" and t["adoptado"]:
            sys.exit("Es adoptado: no sé con qué comando reiniciarlo")
        if not vive(t.get("vigilante"), t.get("vigilante_desde")):
            sys.exit(f"Quedó sin vigilante; el proceso es {t.get('pid')}")
        (FICHAS / f"{t['id']}.orden").write_text(a.accion)
        print(f"{a.accion}: pedido, tarda unos segundos")
    elif a.accion == "reiniciar" and not t["adoptado"]:
        # Pedirlo a mano es aceptar que lo que falló antes no va a estar; lo que sigue en curso se espera igual.
        rotos = {o["id"] for o in pendientes(t, todos()) if o["estado"] not in ACTIVOS}
        t["despues_de"] = [i for i in t.get("despues_de") or [] if i not in rotos]
        t.update(estado="esperando", intento=t["intento"] + 1, reinicios=0, creado=time.time(),
                 orden=buscar(a.detras_de)["orden"] + 1 if a.detras_de else time.time_ns(),
                 inicio=None, fin=None, codigo=None, avance=None, nota="", vigilante=None, pid=None)
        evento(t, "Vuelto a lanzar a pedido")
        lanzar_vigilante(t)
        print("relanzado")
    else:
        sys.exit(f"Ya no está corriendo ({t['estado']})")


PUBLICO = ("id", "nombre", "hilo", "maquinas", "tipo", "exclusivo", "liviano", "estado", "creado", "inicio", "fin", "vence",
           "codigo", "intento", "reinicios", "avance", "cpu", "ultima_linea", "ultima_salida", "ultimo_avance",
           "latido", "sin_avance_min", "max_min", "espera_a", "nota", "eventos", "log")


def cmd_listar(a):
    corte = time.time() - 3600 * a.horas
    lista = [t for t in todos() if t["estado"] in ACTIVOS or (t.get("fin") or t["creado"]) > corte]
    if a.json:  # sin el comando, que puede llevar claves
        print(json.dumps({"ahora": time.time(), "trabajos": [{k: t[k] for k in PUBLICO if t.get(k) not in (None, "", [])}
                                                               for t in lista]}, ensure_ascii=False))
        return
    for t in lista:
        minutos = ((t.get("fin") or time.time()) - (t.get("inicio") or t["creado"])) / 60
        avance = f"{t['avance']}%" if t.get("avance") is not None else ""
        detalle = t["nota"] or ("espera a " + ", ".join(t["espera_a"]) if t.get("espera_a") else t["ultima_linea"])
        print(f"{t['id']}  {t['estado']:<11} {'+'.join(t['maquinas']):<12} {minutos:5.0f} min {avance:>4}  "
              f"{t['nombre']} [{t['hilo']}]  {detalle[:90]}")


def cmd_ver(a):
    t = buscar(a.id)
    print(json.dumps(t, ensure_ascii=False, indent=1))
    if t.get("log"):
        subprocess.run(["tail", "-n", str(a.lineas), t["log"]])


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="orden_", required=True)

    def comunes(s):
        s.add_argument("--nombre", required=True)
        s.add_argument("--hilo", required=True, help="qué hilo lo pidió")
        s.add_argument("--maquina", action="append", required=True, choices=sorted(CUPO), help="repetible")

    def limites(s):
        s.add_argument("--tipo", choices=TIPOS, default="test")
        s.add_argument("--sin-avance-min", type=float, help="minutos sin salida ni CPU para darlo por colgado")
        s.add_argument("--max-min", type=float, help="minutos en total")

    s = sub.add_parser("correr"); comunes(s); limites(s)
    s.add_argument("--exclusivo", action="store_true", help="quiere la máquina para él solo")
    s.add_argument("--liviano", action="store_true",
                   help="test que casi no usa CPU: en la notebook corre a la vez que una compilación "
                        "(no puede usar la carpeta donde se compila)")
    s.add_argument("--usa", action="append", default=[], metavar="CARPETA",
                   help="carpeta donde escribe: dos trabajos con la misma no corren a la vez, aunque el otro falle "
                        "(repetible)")
    s.add_argument("--despues-de", action="append", default=[], metavar="ID",
                   help="correr solo cuando ese trabajo termine bien (repetible)")
    s.add_argument("--reintentos", type=int, help="reinicios si se cuelga")
    s.add_argument("--carpeta", default=".")
    s.add_argument("--al-parar", help="comando de limpieza, p. ej. cerrar lo que quedó del otro lado del SSH")
    s.add_argument("--esperar", action="store_true", help="no volver hasta que termine")
    s.add_argument("cmd", nargs=argparse.REMAINDER)
    s.set_defaults(f=cmd_correr)
    s = sub.add_parser("adoptar"); comunes(s); limites(s)
    s.add_argument("--pid", type=int, required=True); s.add_argument("--log")
    s.add_argument("--permitir-parar", action="store_true")
    s.set_defaults(f=cmd_adoptar)
    s = sub.add_parser("reservar"); comunes(s)
    s.add_argument("--turno-como", help="nombre con el que ese hilo ya pide turnos al árbitro de la M1")
    s.add_argument("--esperar", type=float, default=0, metavar="MIN",
                   help="ponerse primero en la fila y esperar hasta MIN minutos; sin esto, falla si está ocupada")
    s.add_argument("--minutos", type=float, required=True); s.set_defaults(f=cmd_reservar)
    s = sub.add_parser("liberar"); s.add_argument("id"); s.set_defaults(f=cmd_liberar)
    for accion in ("parar", "reiniciar"):
        s = sub.add_parser(accion); s.add_argument("id"); s.set_defaults(f=cmd_orden, accion=accion)
    s.add_argument("--detras-de", metavar="ID", help="volver a la fila justo después de ese trabajo")
    s = sub.add_parser("listar"); s.add_argument("--json", action="store_true")
    s.add_argument("--horas", type=float, default=24); s.set_defaults(f=cmd_listar)
    s = sub.add_parser("ver"); s.add_argument("id"); s.add_argument("--lineas", type=int, default=30)
    s.set_defaults(f=cmd_ver)
    s = sub.add_parser("_vigilar"); s.add_argument("id"); s.set_defaults(f=lambda a: vigilar(a.id))

    a = p.parse_args()
    for d in (BASE, FICHAS, LOGS):
        d.mkdir(parents=True, exist_ok=True, mode=0o700)
    a.f(a)


if __name__ == "__main__":
    main()
