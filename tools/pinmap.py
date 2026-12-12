# SPDX-License-Identifier: GPL-3.0-or-later
"""Orijinal yazılımda GPIO kullanımını özetler. Kullanım: python3 tools/pinmap.py DOSYA.BIN  (capstone gerekir)"""
import re
import sys
from collections import defaultdict

from capstone import CS_ARCH_RISCV, CS_MODE_RISCV32, CS_MODE_RISCVC, Cs

BASE, CODE = 0x6400, 0x2E0
GPIO = {0x40010800 + i * 0x400: "ABCDE"[i] for i in range(5)}
PERIPH = {0x40000000: "TIM2", 0x40000400: "TIM3", 0x40000800: "TIM4", 0x40000C00: "TIM5", 0x40012C00: "TIM1", 0x40013400: "TIM8",
          0x40012400: "ADC1", 0x40012800: "ADC2", 0x40007400: "DAC", 0x40013000: "SPI1", 0x40003800: "SPI2", 0x40006C00: "BKP", 0x40007000: "PWR"}
REG = {0: "CFGLR", 4: "CFGHR", 8: "INDR", 12: "OUTDR", 16: "BSHR", 20: "BCR"}
data = open(sys.argv[1], "rb").read()
md = Cs(CS_ARCH_RISCV, CS_MODE_RISCV32 | CS_MODE_RISCVC)
md.skipdata = True
code = list(md.disasm(data[CODE:], BASE + CODE))


def num(s):
    try:
        return int(s, 0)
    except ValueError:
        return None


val, calls, direct, per = {"zero": 0}, defaultdict(list), defaultdict(list), defaultdict(list)
func = code[0].address
CALLER = ["ra"] + [f"t{i}" for i in range(7)] + [f"a{i}" for i in range(8)]
for i in code:
    m, o = i.mnemonic.removeprefix("c."), [x.strip() for x in i.op_str.split(",")]
    if m in ("addi16sp", "addi") and o[0] == "sp" and (num(o[-1]) or 0) < 0:
        func, val = i.address, {"zero": 0}
    mem = re.fullmatch(r"(-?\w+)\((\w+)\)", o[-1]) if o else None
    if mem and m[0] in "ls" and mem[2] in val:
        a = (val[mem[2]] + int(mem[1], 0)) & 0xFFFFFFFF
        if a & ~0x3FF in GPIO:
            v = val.get(o[0]) if m[0] == "s" else None
            direct[GPIO[a & ~0x3FF], REG.get(a & 0x3FF, hex(a & 0x3FF)), m, hex(v) if v is not None else "?"].append(i.address)
        elif a & ~0x3FF in PERIPH:
            per[PERIPH[a & ~0x3FF]].append(func)
    if m in ("jal", "call", "jalr"):
        t = num(o[-1])
        if m == "jal" and t is not None:
            t += i.address if abs(t) < 0x100000 and "-" in o[-1] or t < BASE else 0
            a0, a1 = val.get("a0"), val.get("a1")
            if a0 in GPIO:
                calls[t].append((GPIO[a0], a1, val.get("a2"), i.address, func))
            elif a0 in PERIPH:
                per[PERIPH[a0]].append(func)
        for r in CALLER:
            val.pop(r, None)
        continue
    if not o or not o[0]:
        continue
    r = None
    if m == "lui":
        r = (num(o[1]) & 0xFFFFF) << 12
    elif m == "li":
        r = num(o[1])
    elif m == "mv":
        r = val.get(o[1])
    elif m == "addi":
        s, n = (o[1], o[2]) if len(o) == 3 else (o[0], o[1])
        r = val[s] + num(n) if s in val and num(n) is not None else None
    if m[0] != "s" or m in ("sub", "sll", "slli", "srl", "srli", "sra", "srai", "slt", "sltu"):
        if m[0] != "b":
            val.pop(o[0], None)
            if r is not None:
                val[o[0]] = r & 0xFFFFFFFF


def pins(x):
    return "?" if x is None else "+".join(str(b) for b in range(16) if x >> b & 1) if 0 < x <= 0xFFFF else hex(x)


for t, cs in sorted(calls.items(), key=lambda q: -len(q[1])):
    print(f"\nişlev {t:#x} ({len(cs)} çağrı)")
    by = defaultdict(list)
    for port, p, a2, at, fn in cs:
        by[f"P{port}{pins(p)}" + ("" if a2 is None else f" a2={a2:#x}")].append(f"{fn:x}")
    for k in sorted(by):
        print("  ", k, len(by[k]), "işlevler:", " ".join(sorted(set(by[k]))[:7]))
print("\ndoğrudan yazmaç")
for k, v in sorted(direct.items()):
    print("  ", *k, len(v), " ".join(f"{a:x}" for a in v[:5]))
print("\nçevre birimleri")
for k, v in per.items():
    print("  ", k, " ".join(sorted({f"{a:x}" for a in v})[:10]))
