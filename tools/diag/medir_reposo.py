"""El trabajo de tools/diag/medir_reposo.sh (la explicación y el uso, allá)."""

import argparse
import ctypes
import json
import os
import re
import signal
import statistics
import subprocess
import sys
import time
from collections import defaultdict
from datetime import datetime
from pathlib import Path

LISTO = re.compile(r"^(\S+Z) .*arranque terminado")
libc = ctypes.CDLL("/usr/lib/libSystem.B.dylib", use_errno=True)


class Uso(ctypes.Structure):  # struct rusage_info_v4 (sys/resource.h)
    _fields_ = [("uuid", ctypes.c_uint8 * 16)] + [(n, ctypes.c_uint64) for n in (
        "user system idle_wk int_wk pageins wired resident footprint inicio fin h_user h_system h_idle_wk h_int_wk "
        "h_pageins h_elapsed leidos escritos q_def q_mant q_fondo q_util q_leg q_ini q_inter fact_sys serv_sys "
        "log_writes max_foot instrucciones ciclos energia serv_energia int_max_foot runnable").split()]


class Tarea(ctypes.Structure):  # struct proc_taskinfo (sys/proc_info.h)
    _fields_ = [(n, ctypes.c_uint64) for n in "virtual resident user system t_user t_system".split()] + [
        (n, ctypes.c_int32) for n in
        "politica faltas pageins cow msj_e msj_r sys_mach sys_unix csw hilos corriendo prioridad".split()]


class Base(ctypes.Structure):
    _fields_ = [("num", ctypes.c_uint32), ("den", ctypes.c_uint32)]


base = Base()
libc.mach_timebase_info(ctypes.byref(base))


def contadores(pid):
    u, t = Uso(), Tarea()
    if libc.proc_pid_rusage(pid, 4, ctypes.byref(u)) != 0:
        return None
    if libc.proc_pidinfo(pid, 4, ctypes.c_uint64(0), ctypes.byref(t), ctypes.sizeof(t)) != ctypes.sizeof(t):
        return None
    return {"cpu_s": (u.user + u.system) * base.num / base.den / 1e9, "instr": u.instrucciones, "ciclos": u.ciclos,
            "csw": t.csw, "mem_mb": u.footprint / 1048576, "hilos": t.hilos}


def procesos(app):
    """{pid: nombre} de lo que corre desde ESA .app (por la ruta entera del ejecutable)."""
    r = {}
    raiz = str(app) + "/"
    for l in subprocess.run(["ps", "-axo", "pid=,comm="], capture_output=True, text=True).stdout.splitlines():
        pid, _, ruta = l.strip().partition(" ")
        if ruta.startswith(raiz):
            r[int(pid)] = os.path.basename(ruta)
    return r


def gpu():
    s = subprocess.run(["ioreg", "-r", "-d", "1", "-c", "IOAccelerator"], capture_output=True, text=True).stdout
    m = re.search(r'"Device Utilization %"=(\d+)', s)
    return int(m.group(1)) if m else None


def bloqueada():
    s = subprocess.run(["ioreg", "-n", "Root", "-d1", "-a"], capture_output=True, text=True).stdout
    return bool(re.search(r"IOConsoleLocked</key>\s*<true/>", s))


def abrir(app, datos, args):
    t0 = time.time()
    subprocess.run(["open", "-n", "--env", f"BA_DATA_ROOT={datos}", str(app), "--args", "--test", "--no-recovery-ui",
                    *args], check=True)
    log = datos / "Logs" / "app.log"
    while time.time() - t0 < 120:
        if log.exists():
            for l in log.read_text(errors="replace").splitlines():
                m = LISTO.match(l)
                if m:
                    t = datetime.fromisoformat(m.group(1).replace("Z", "+00:00")).timestamp()
                    if t >= t0:
                        return t0, t - t0
        time.sleep(0.2)
    raise SystemExit(f"la app no terminó de arrancar en 120 s (ver {log})")


def cerrar(app):
    """Cierre ordenado: SIGTERM al launcher, que baja a los demás. Devuelve lo que hubo que matar."""
    ps = procesos(app)
    lanz = [p for p, n in ps.items() if n not in ("ba-app", "ba-gateway") and
            Path(subprocess.run(["ps", "-o", "comm=", "-p", str(p)], capture_output=True, text=True).stdout.strip()
                 ).parent.name == "MacOS"]
    for p in lanz or list(ps):
        try:
            os.kill(p, signal.SIGTERM)
        except ProcessLookupError:
            pass
    fin = time.time() + 25
    while time.time() < fin and procesos(app):
        time.sleep(0.25)
    quedaron = procesos(app)
    for p in quedaron:
        try:
            os.kill(p, signal.SIGKILL)
        except ProcessLookupError:
            pass
    return sorted(quedaron.values())


def hilos_del_perfil(datos, desde, hasta):
    r = {}
    for arch in sorted((datos / "Logs").glob("perfil-*.jsonl")):
        suma, n = defaultdict(float), 0
        for l in arch.read_text(errors="replace").splitlines():
            try:
                d = json.loads(l)
            except ValueError:
                continue
            if desde <= d.get("t", 0) / 1000 <= hasta:
                n += 1
                for h in d["hilos"]:
                    suma[h["nombre"]] += h["cpu"]
        if n:
            r[arch.stem[7:]] = {k: round(v / n, 4) for k, v in sorted(suma.items(), key=lambda x: -x[1])[:25]}
    return r


def corrida(app, datos, asentar, medir, args):
    t0, arranque = abrir(app, datos, args)
    time.sleep(max(0, t0 + arranque + asentar - time.time()))
    a, ta = {p: contadores(p) for p in procesos(app)}, time.time()
    gpus = []
    while time.time() - ta < medir:
        gpus.append(gpu())
        time.sleep(min(2, max(0, ta + medir - time.time())))
    ahora = procesos(app)
    b, tb = {p: contadores(p) for p in ahora}, time.time()
    dt = tb - ta
    por = defaultdict(lambda: defaultdict(float))
    for p, nombre in ahora.items():
        if not b[p]:
            continue
        ini = a.get(p) or {"cpu_s": 0, "instr": 0, "ciclos": 0, "csw": 0}
        x = por[nombre]
        x["procesos"] += 1
        x["cpu_nucleos"] += (b[p]["cpu_s"] - ini["cpu_s"]) / dt
        x["instr_mm_s"] += (b[p]["instr"] - ini["instr"]) / dt / 1e6
        x["ciclos_mm_s"] += (b[p]["ciclos"] - ini["ciclos"]) / dt / 1e6
        x["csw_s"] += (b[p]["csw"] - ini["csw"]) / dt
        x["mem_mb"] += b[p]["mem_mb"]
        x["hilos"] += b[p]["hilos"]
    total = defaultdict(float)
    for x in por.values():
        for k, v in x.items():
            total[k] += v
    g = [v for v in gpus if v is not None]
    r = {"arranque_s": arranque, "gpu_maquina_pct": statistics.mean(g) if g else None, "pantalla_bloqueada": bloqueada(),
         "por_proceso": {k: dict(v) for k, v in por.items()}, "total": dict(total), "hilos": hilos_del_perfil(datos, ta, tb),
         "cambiaron": sorted(set(a) ^ set(b))}
    r["hubo_que_matar"] = cerrar(app)
    return r


def resumen(casos, dir_):
    filas = [("arranque_s", "arranque a ventana (s)", 1), ("gpu_maquina_pct", "GPU de la máquina (%)", 1)]
    cols = [("cpu_nucleos", "CPU (núcleos)", 3), ("instr_mm_s", "instr. (M/s)", 0), ("csw_s", "cambios ctx/s", 0),
            ("mem_mb", "memoria (MB)", 0), ("hilos", "hilos", 0), ("procesos", "procesos", 0)]

    def celda(v, d):
        v = [x for x in v if x is not None]
        return "-" if not v else f"{statistics.median(v):.{d}f} ({min(v):.{d}f}–{max(v):.{d}f})"

    for c in casos:
        cs = json.loads((dir_ / c / "resultado.json").read_text())["corridas"]
        print(f"\n## {c}: mediana (mínimo–máximo) de {len(cs)}")
        for k, n, d in filas:
            print(f"{n}: {celda([x[k] for x in cs], d)}")
        print("\n| proceso | " + " | ".join(n for _, n, _ in cols) + " |\n|" + "---|" * (len(cols) + 1))
        nombres = sorted({p for x in cs for p in x["por_proceso"]})
        for p in ["TOTAL", *nombres]:
            f = [x["total"] if p == "TOTAL" else x["por_proceso"].get(p, {}) for x in cs]
            print(f"| {p} | " + " | ".join(celda([y.get(k, 0) for y in f], d) for k, _, d in cols) + " |")
        for proc in sorted({p for x in cs for p in x["hilos"]}):
            juntos = defaultdict(list)
            for x in cs:
                for h, v in x["hilos"].get(proc, {}).items():
                    juntos[h].append(v)
            orden = sorted(((statistics.median(v), h) for h, v in juntos.items()), reverse=True)[:12]
            print(f"\nhilos de {proc} (núcleos): " + ", ".join(f"{h} {v:.3f}" for v, h in orden))
        raro = [f"corrida {i + 1}: {k} = {x[k]}" for i, x in enumerate(cs)
                for k in ("hubo_que_matar", "cambiaron", "pantalla_bloqueada") if x[k]]
        if raro:
            print("\nOJO: " + "; ".join(raro))


def main():
    raiz = Path(sys.argv[1])
    p = argparse.ArgumentParser(prog="medir_reposo.sh")
    p.add_argument("--caso", default="base")
    p.add_argument("--app", type=Path, default=raiz / "dist" / "BroadcastAppliance.app")
    p.add_argument("--veces", type=int, default=3)
    p.add_argument("--asentar", type=float, default=60)
    p.add_argument("--medir", type=float, default=60)
    p.add_argument("--preparar", type=Path)
    p.add_argument("--resumen", nargs="+")
    p.add_argument("args", nargs="*")
    o = p.parse_args(sys.argv[2:])
    dir_ = raiz / "build-reposo"
    if o.resumen:
        return resumen(o.resumen, dir_)
    app = o.app.resolve()
    if procesos(app):
        raise SystemExit("esa .app ya está abierta: cerrala antes de medir")
    datos = dir_ / o.caso / "datos"
    try:
        if not datos.exists():
            datos.mkdir(parents=True)
            print("primera vez: se abre y se cierra sin medir", flush=True)
            abrir(app, datos, o.args)
            # Hasta que el launcher termine de leer el bundle (deja escrito qué verificó).
            fin = time.time() + 120
            while time.time() < fin and not (datos / "Cache" / "integridad.txt").exists():
                time.sleep(0.5)
            cerrar(app)
        if o.preparar:
            subprocess.run([str(o.preparar), str(datos)], check=True)
        cs = []
        for i in range(o.veces):
            cs.append(corrida(app, datos, o.asentar, o.medir, o.args))
            print(f"corrida {i + 1}/{o.veces}: {cs[-1]['total']['cpu_nucleos']:.3f} núcleos, "
                  f"arranque {cs[-1]['arranque_s']:.1f} s", flush=True)
    finally:
        cerrar(app)
    (dir_ / o.caso / "resultado.json").write_text(json.dumps(
        {"app": str(app), "asentar": o.asentar, "medir": o.medir, "args": o.args, "corridas": cs}, indent=1))
    resumen([o.caso], dir_)


main()
