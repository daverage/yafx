#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Short counted loops -> the chip's hardware loop (docs/research/OPTIMISATION-PLAN.md, 4a).

    reploops.py IN.s OUT.s OUT.o -- ASSEMBLER [ARGS...]

IN.s is the new compiler's assembly (clang -S). A loop of one block that ends in `if (--rN != 0) goto LABEL` becomes
`rep rN { ... }` and `if (rN != 0) goto LABEL`: the same instructions in the same order, without a jump on every pass (7.5 to 10
cycles). The jump after it is needed: ONE REP RUNS AT MOST 32 TIMES. From a count of 32 up it runs (count & 31) + 1 times and
leaves the rest in rN (64: once, 63 left; then 32 times, 31 left; then 31), measured on the chip. Such a loop runs its body at
least once and leaves rN at 0, and so does this. Left alone: a loop that names rN in its
body, one with a label, a jump, a call or a block inside, one in a hand-written routine (*_asm), and one whose body does not
fit in rep's 32 bytes (measured: the unchanged assembly is assembled first, with every body's length in a section)."""
import os, re, struct, subprocess, sys

END = re.compile(r"^\s*if \(--(r\d+) != 0\) goto (\S+)\s*$")
LABEL = re.compile(r"^([.\w$]+):")
BAD = re.compile(r"\b(goto|call|rep|rts|rti|if|iff|ifs|ifeq|ifne|tbb|tbh|trigger|idle|lockset|lockclr|cli|sti|csync)\b|[{}]\s*$|^\s*\.")

def code(line):
    return line.split(";", 1)[0].rstrip()

def find(lines):
    """[(label line, end line, register)]"""
    out = []; label = None; asm = hand = False
    for i, raw in enumerate(lines):
        if "#APP" in raw or "InlineAsm Start" in raw: asm = True
        if "#NO_APP" in raw or "InlineAsm End" in raw: asm = False; label = None; continue
        s = code(raw)
        if not s.strip(): continue
        m = LABEL.match(s)
        if m:
            if not m[1].startswith(".L"): hand = m[1].endswith("_asm")
            label = None if asm or hand else (i, m[1]); continue
        m = END.match(s)
        if m and label and m[2] == label[1]:
            body = [code(x) for x in lines[label[0] + 1:i] if code(x).strip()]
            reg = m[1]; n = int(reg[1:])
            uses = any(re.search(rf"\b{reg}\b", b) or any(min(int(a), int(z)) <= n <= max(int(a), int(z)) for a, z in re.findall(r"r(\d+)-r(\d+)", b)) for b in body)
            if body and not uses: out.append((label[0], i, reg))
            label = None
        elif BAD.search(s): label = None
    return out

def run(asm, text, dst, obj):
    open(dst, "w").write("\n".join(text) + "\n")
    r = subprocess.run(asm + ["-c", dst, "-o", obj], capture_output=True, text=True)
    if r.returncode: sys.exit("reploops: the assembler refuses it:\n" + r.stderr[:2000])

def section(path, name):
    b = open(path, "rb").read(); off, = struct.unpack_from("<I", b, 32); size, num, stri = struct.unpack_from("<3H", b, 46)
    h = [struct.unpack_from("<10I", b, off + i * size) for i in range(num)]; names = b[h[stri][4]:]
    for x in h:
        if names[x[0]:names.index(b"\0", x[0])] == name.encode(): return b[x[4]:x[4] + x[5]]
    sys.exit("reploops: no section " + name)

def main():
    a = sys.argv[1:]; k = a.index("--"); src, dst, obj = a[:k]; asm = a[k + 1:]
    lines = open(src).read().split("\n"); loops = find(lines); t = list(lines)
    for i, (x, z, _) in enumerate(loops):
        t[x] += f"\n.Lreploop_a{i}:"; t[z] = f".Lreploop_z{i}:\n" + t[z]
    t.append('\t.section .reploops,"",@progbits'); t += [f"\t.long .Lreploop_z{i}-.Lreploop_a{i}" for i in range(len(loops))]
    run(asm, t, dst + ".len.s", obj); size = struct.unpack(f"<{len(loops)}I", section(obj, ".reploops")); os.remove(dst + ".len.s")
    keep = [l for l, n in zip(loops, size) if 2 <= n <= 32]
    t = list(lines)
    for x, z, reg in keep:
        name = LABEL.match(code(lines[x]))[1]
        t[x] += f"\n\trep {reg} {{"; t[z] = f"\t}}\n\tif ({reg} != 0) goto {name}"
    run(asm, t, dst, obj)
    print(f"reploops: {len(keep)} of {len(loops)} counted loops use rep; the others are longer than 32 bytes")

if __name__ == "__main__": main()
