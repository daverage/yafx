#!/usr/bin/env python3
"""engine/px_nam_factory.h's weights from 32-bit floats (as tools/mk_nam_factory.py of OpenPocket v98 wrote them) to 24-bit fixed point, three bytes each,
one scale a model: 67 KB of flash in place of 90. The network runs on Q24 integers made from them (px_nam.c pxn_load), so what is lost is below 2^-20.
usage: pack_nam_factory.py FLOAT_HEADER OUT"""
import re, sys
src = open(sys.argv[1], encoding="utf-8").read()
head, body = src.split("static const float PXN_FW", 1)
rows = [[float(x.rstrip("f")) for x in re.findall(r"[-+]?\d[\d.]*(?:e[-+]?\d+)?f?", r)] for r in re.findall(r"\{([^{}]+)\}", body)]
assert rows and all(len(r) == 1871 for r in rows), [len(r) for r in rows]
out = [head.rstrip(), "/* the weights: little-endian 24-bit integers over 2^PXN_FQ[m] (tools/pack_nam_factory.py; read by loads only: .pxbank, firmware/app.ld) */"]
qs, data = [], []
for r in rows:
    q = 23
    while max(abs(x) for x in r) * 2 ** q >= 8388607: q -= 1
    qs.append(q)
    data.append([round(x * 2 ** q) & 0xFFFFFF for x in r])
out.append("static const uint8_t PXN_FQ[PX_NAM_NFACT] = {" + ", ".join(map(str, qs)) + "};")
out.append("static const uint8_t PXN_FW3[PX_NAM_NFACT][PXN_NW * 3] PXN_BANK = {")
for d in data:
    b = [x for v in d for x in (v & 255, v >> 8 & 255, v >> 16)]
    out.append("{" + ",\n".join(",".join(map(str, b[i:i + 40])) for i in range(0, len(b), 40)) + "},")
out.append("};\n")
open(sys.argv[2], "w", encoding="utf-8").write("\n".join(out))
print("scales", qs)
