#!/usr/bin/env python3
"""El modelo de edad de dlib (dnn_age_predictor_v1, CC0) como ONNX.

Uso: convertir.py red.xml edad.onnx   (red.xml: dlib::net_to_xml de la red del ejemplo)
Entra BGR 0..255 NCHW 64x64 (como los otros modelos de rostros); sale la probabilidad de cada edad, 0 a 80.
"""
import re, sys
import numpy as np, onnx
from onnx import helper as h, numpy_helper as nh, TensorProto as T

capas, act = [], None
for l in open(sys.argv[1]):
    if l.startswith("<layer"):
        act = {"tipo": re.search(r"type='(\w+)'", l)[1], "id": (re.search(r" id='(\d+)'", l) or [0, 0])[1], "cab": "", "nums": []}
        capas.append(act)
    elif act is not None:
        if l.startswith("<") and not l.startswith("</"): act["cab"] += l
        elif not l.startswith("<") and l.strip(): act["nums"].append(l)
capas.reverse()
nodos, pesos, n = [], [], 0
def peso(a, t=np.float32):
    global n; n += 1; k = f"p{n}"; pesos.append(nh.from_array(np.asarray(a, t), k)); return k
def nodo(op, ent, **k):
    global n; n += 1; s = f"x{n}"; nodos.append(h.make_node(op, ent, [s], **k)); return s
def at(c, k): return int(re.search(rf"\b{k}='(\d+)'", c)[1])
def llenar(x, forma, a): # add_prev de dlib completa con ceros al final
    f = [b - c for b, c in zip(a, forma)]
    return x if not any(f) else nodo("Pad", [x, peso([0, 0, 0, 0, 0] + f, np.int64)], mode="constant")
marcas = {}
x, forma = None, None
for c in capas:
    cab = c["cab"]; v = np.array(" ".join(c["nums"]).split(), np.float32)
    if c["tipo"] == "input":
        m = [float(re.search(rf" {k}='([\d.]+)'", cab)[1]) for k in "rgb"]
        rgb = nodo("Gather", ["bgr", peso([2, 1, 0], np.int64)], axis=1)
        x = nodo("Mul", [nodo("Sub", [rgb, peso(np.reshape(m, (1, 3, 1, 1)))]), peso(1 / 256)]); forma = [3, 64, 64]
    elif c["tipo"] == "tag": marcas[c["id"]] = (x, forma)
    elif c["tipo"] == "skip": x, forma = marcas[c["id"]]
    elif "<con " in cab:
        k, r, s, p = at(cab, "num_filters"), at(cab, "nr"), at(cab, "stride_y"), at(cab, "padding_y")
        w = v[: k * forma[0] * r * r].reshape(k, forma[0], r, r); b = v[w.size:]; assert b.size == k, (b.size, k)
        x = nodo("Conv", [x, peso(w), peso(b)], strides=[s, s], pads=[p] * 4); d = (forma[1] + 2 * p - r) // s + 1; forma = [k, d, d]
    elif "<affine_con" in cab:
        g, b = np.split(v, 2); assert g.size == forma[0]
        x = nodo("Add", [nodo("Mul", [x, peso(g.reshape(1, -1, 1, 1))]), peso(b.reshape(1, -1, 1, 1))])
    elif "<relu" in cab: x = nodo("Relu", [x])
    elif "<max_pool" in cab or "<avg_pool" in cab:
        r = at(cab, "nr")
        if r == 0: x = nodo("Flatten", [nodo("GlobalAveragePool", [x])]); forma = [forma[0]]; continue
        s = at(cab, "stride_y"); x = nodo("MaxPool" if "max" in cab else "AveragePool", [x], kernel_shape=[r, r], strides=[s, s])
        d = (forma[1] - r) // s + 1; forma = [forma[0], d, d]
    elif "<add_prev" in cab:
        y, fy = marcas[re.search(r"tag='(\d+)'", cab)[1]]; f = [max(a, b) for a, b in zip(forma, fy)]
        x = nodo("Add", [llenar(x, forma, f), llenar(y, fy, f)]); forma = f
    elif "<fc " in cab:
        v = v.reshape(forma[0] + 1, -1); x = nodo("Gemm", [x, peso(v[:-1]), peso(v[-1])])
    elif "<loss" in cab: nodos.append(h.make_node("Softmax", [x], ["edades"], axis=1))
g = h.make_graph(nodos, "edad", [h.make_tensor_value_info("bgr", T.FLOAT, ["n", 3, 64, 64])], [h.make_tensor_value_info("edades", T.FLOAT, ["n", 81])], pesos)
m = h.make_model(g, opset_imports=[h.make_opsetid("", 13)], producer_name="broadcast-appliance", doc_string="dnn_age_predictor_v1 (Cydral Technology), CC0 1.0")
m.ir_version = 8; onnx.checker.check_model(m); onnx.save(m, sys.argv[2])
