# SPDX-License-Identifier: GPL-3.0-or-later
"""Glif sıkıştırma; ui/gfx.c'deki gfx_text açar."""


def rle(a):
    """4 bit kapsama dizisi -> nibble akışı: 1-14 düz; 0 ve 15 ardından (koşu - 1) nibble'ı. Soldaki nibble üstte."""
    n, i = [], 0
    while i < len(a):
        v, j = a[i], i + 1
        if v in (0, 15):
            while j < len(a) and a[j] == v and j - i < 16:
                j += 1
            n += [v, j - i - 1]
        else:
            n.append(v)
        i = j
    n += [0] * (len(n) % 2)
    return bytes(n[k] << 4 | n[k + 1] for k in range(0, len(n), 2))
