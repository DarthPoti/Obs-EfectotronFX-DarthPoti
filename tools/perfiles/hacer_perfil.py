#!/usr/bin/env python3
"""EfectotronFX by DarthPoti - monta un perfil de ejemplo (JSON) a partir de
referencias sacadas con tests/detector_clips ("w h base64" por linea).

  hacer_perfil.py salida.json id "Nombre" exe1,exe2 \
      tipo:x,y,w,h:archivo.ref [tipo:x,y,w,h:archivo.ref ...]

Los clips solo se usan para sacar las referencias: no se publican.
SPDX-License-Identifier: GPL-3.0-or-later"""
import json
import sys

out, pid, name, exes = sys.argv[1:5]
moments = []
for spec in sys.argv[5:]:
    kind, rect, path = spec.split(":", 2)
    refs = []
    for line in open(path):
        w, h, b = line.split()
        refs.append({"w": int(w), "h": int(h), "rgb": b})
    moments.append({"tipo": kind,
                    "recuadro": [{"value": float(v)} for v in rect.split(",")],
                    "umbral": 0.75, "referencias": refs})
data = {"formato": 1, "id": pid, "nombre": name,
        "ejecutables": [{"value": e} for e in exes.split(",") if e],
        "momentos": moments}
json.dump(data, open(out, "w"), indent=1)
print(out, len(moments), "momentos")
